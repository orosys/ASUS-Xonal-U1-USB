// SPDX-License-Identifier: GPL-3.0-or-later
// Xonar HID protocol: xonard, Copyright 2012-2013 Alessandro Pignotti,
// edited 2015 Giuseppe Cuccu. Windows port/changes: 2026-10-18. See LICENSE.
#include <windows.h>
#include <setupapi.h>
#include <hidsdi.h>
#include <hidpi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <propvarutil.h>
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "protocol.hpp"

namespace {
constexpr UINT WM_DIAL=WM_APP+1, WM_CONNECTION=WM_APP+2, WM_TRAY=WM_APP+3;
constexpr UINT_PTR T_APPLY=1, T_HIDE=2, T_POLL=3, T_REFRESH=4;
constexpr UINT ID_EXIT=100, ID_STATUS=101;
constexpr unsigned TOAST_MS=2200;
HWND controlWindow=nullptr, toastWindow=nullptr;
HANDLE stopEvent=nullptr;
std::atomic<bool> desiredMute{false}, connected{false};
std::atomic<unsigned> resumeGeneration{0};
std::mutex logMutex;
std::wstring logPath;
int pendingSteps=0; bool pendingClick=false;
bool previewOnly=false;
bool refreshPending=false;
UINT taskbarCreated=0;
float shownVolume=0; bool shownMute=false;
std::wstring shownDevice=L"Xonar U1";
UINT dpi=96;

template<class T> struct Com {
    T* value=nullptr;
    ~Com(){if(value)value->Release();}
    Com()=default; Com(const Com&)=delete; Com& operator=(const Com&)=delete;
    T** put(){if(value){value->Release();value=nullptr;}return &value;}
    T* operator->()const{return value;}
    explicit operator bool()const{return value!=nullptr;}
};
struct Handle {
    HANDLE value=INVALID_HANDLE_VALUE;
    explicit Handle(HANDLE h=INVALID_HANDLE_VALUE):value(h){}
    ~Handle(){if(value && value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    Handle(const Handle&)=delete; Handle& operator=(const Handle&)=delete;
};
Com<IMMDeviceEnumerator> enumerator;
void log(const std::wstring& text) {
    std::lock_guard<std::mutex> lock(logMutex);
    if(logPath.empty())return;
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if(GetFileAttributesExW(logPath.c_str(),GetFileExInfoStandard,&data) && (data.nFileSizeHigh || data.nFileSizeLow>262144)) {
        MoveFileExW(logPath.c_str(),(logPath+L".previous").c_str(),MOVEFILE_REPLACE_EXISTING);
    }
    SYSTEMTIME now{};GetLocalTime(&now);
    wchar_t stamp[80]{};swprintf_s(stamp,L"%04u-%02u-%02u %02u:%02u:%02u ",now.wYear,now.wMonth,now.wDay,now.wHour,now.wMinute,now.wSecond);
    std::wofstream file(logPath.c_str(),std::ios::app);file<<stamp<<text<<L'\n';
}
void logError(const wchar_t* what,DWORD code){log(std::wstring(what)+L": "+std::to_wstring(code));}
int px(int value){return MulDiv(value,dpi,96);}

struct AudioState {float volume=0;bool mute=false;std::wstring name;};
bool endpoint(Com<IMMDevice>& device,Com<IAudioEndpointVolume>& volume) {
    if(!enumerator)return false;
    HRESULT hr=enumerator->GetDefaultAudioEndpoint(eRender,eMultimedia,device.put());
    if(SUCCEEDED(hr))hr=device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,reinterpret_cast<void**>(volume.put()));
    if(FAILED(hr)){logError(L"Default audio endpoint",static_cast<DWORD>(hr));return false;}
    return true;
}
bool readState(AudioState& state) {
    Com<IMMDevice> device;Com<IAudioEndpointVolume> volume;
    if(!endpoint(device,volume))return false;
    BOOL muted=FALSE;
    if(FAILED(volume->GetMasterVolumeLevelScalar(&state.volume)) || FAILED(volume->GetMute(&muted)))return false;
    state.mute=muted!=FALSE;
    Com<IPropertyStore> props;
    if(SUCCEEDED(device->OpenPropertyStore(STGM_READ,props.put()))) {
        PROPVARIANT name;PropVariantInit(&name);
        if(SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName,&name)) && name.vt==VT_LPWSTR && name.pwszVal)state.name=name.pwszVal;
        PropVariantClear(&name);
    }
    if(state.name.empty())state.name=L"Default output";
    return true;
}
bool changeAudio(int steps,bool click) {
    Com<IMMDevice> device;Com<IAudioEndpointVolume> volume;
    if(!endpoint(device,volume))return false;
    HRESULT hr=S_OK;
    if(steps) {
        float current=0,minimum=0,maximum=0,increment=0;
        hr=volume->GetMasterVolumeLevel(&current);
        if(SUCCEEDED(hr))hr=volume->GetVolumeRange(&minimum,&maximum,&increment);
        if(SUCCEEDED(hr) && std::isfinite(current) && minimum<maximum) {
            float step=std::max(1.0f,increment);
            hr=volume->SetMasterVolumeLevel(std::clamp(current+steps*step,minimum,maximum),nullptr);
        } else {
            // Windows exposes software endpoint steps when hardware dB is absent.
            for(int i=0;i<std::min(std::abs(steps),128);++i) {
                hr=steps>0?volume->VolumeStepUp(nullptr):volume->VolumeStepDown(nullptr);
                if(FAILED(hr))break;
            }
        }
    }
    if(click) {
        BOOL muted=FALSE;
        HRESULT muteHr=volume->GetMute(&muted);
        if(SUCCEEDED(muteHr))muteHr=volume->SetMute(!muted,nullptr);
        if(FAILED(muteHr))hr=muteHr;
    }
    if(FAILED(hr)){logError(L"Audio control",static_cast<DWORD>(hr));return false;}
    return true;
}

void drawToast(HDC dc,RECT client) {
    using namespace Gdiplus;
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(255,31,32,37));
    const float scale=static_cast<float>(dpi)/96;
    g.ScaleTransform(scale,scale);
    SolidBrush white(Color(255,245,245,248)), secondary(Color(255,185,187,197));
    PointF speaker[]={{21,38},{29,38},{39,29},{39,62},{29,53},{21,53}};
    g.FillPolygon(&white,speaker,6);
    Pen line(Color(255,245,245,248),2.3f);
    if(shownMute) {g.DrawLine(&line,46,36,59,55);g.DrawLine(&line,59,36,46,55);}
    else if(shownVolume>0) {g.DrawArc(&line,36,34,18,23,-55,110);if(shownVolume>=.5f)g.DrawArc(&line,32,27,32,37,-55,110);}
    FontFamily family(L"Segoe UI");Font titleFont(&family,17,FontStyleBold,UnitPixel),deviceFont(&family,12,FontStyleRegular,UnitPixel);
    std::wstring title=shownMute?L"음소거":L"볼륨  "+std::to_wstring(static_cast<int>(std::lround(shownVolume*100)))+L"%";
    StringFormat format;format.SetTrimming(StringTrimmingEllipsisCharacter);format.SetFormatFlags(StringFormatFlagsNoWrap);
    g.DrawString(title.c_str(),-1,&titleFont,RectF(78,14,238,25),&format,&white);
    g.DrawString(shownDevice.c_str(),-1,&deviceFont,RectF(78,43,238,20),&format,&secondary);
    SolidBrush track(Color(255,77,79,88)),fill(Color(255,221,224,239));
    g.FillRectangle(&track,78,74,238,5);
    g.FillRectangle(&fill,RectF(78,74,238*(shownMute?0:shownVolume),5));
    (void)client;
}
LRESULT CALLBACK toastProc(HWND window,UINT message,WPARAM wp,LPARAM lp) {
    if(message==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(message==WM_ERASEBKGND)return 1;
    if(message==WM_PAINT) {
        PAINTSTRUCT paint;HDC dc=BeginPaint(window,&paint);RECT area{};GetClientRect(window,&area);
        HDC memory=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,area.right,area.bottom);
        HGDIOBJ old=SelectObject(memory,bitmap);drawToast(memory,area);BitBlt(dc,0,0,area.right,area.bottom,memory,0,0,SRCCOPY);
        SelectObject(memory,old);DeleteObject(bitmap);DeleteDC(memory);EndPaint(window,&paint);return 0;
    }
    return DefWindowProcW(window,message,wp,lp);
}
void showToast(const AudioState& state) {
    shownVolume=std::clamp(state.volume,0.0f,1.0f);shownMute=state.mute;shownDevice=state.name;
    POINT pointer{};GetCursorPos(&pointer);HMONITOR monitor=MonitorFromPoint(pointer,MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};info.cbSize=sizeof(info);GetMonitorInfoW(monitor,&info);
    // Windows per-monitor DPI, including when moving between monitors.
    UINT newDpi=GetDpiForWindow(toastWindow);if(newDpi)dpi=newDpi;
    int width=px(340),height=px(100);
    SetWindowPos(toastWindow,HWND_TOPMOST,info.rcWork.left+(info.rcWork.right-info.rcWork.left-width)/2,info.rcWork.bottom-px(44)-height,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    UINT after=GetDpiForWindow(toastWindow);
    if(after && after!=dpi) {
        dpi=after;width=px(340);height=px(100);
        SetWindowPos(toastWindow,HWND_TOPMOST,info.rcWork.left+(info.rcWork.right-info.rcWork.left-width)/2,info.rcWork.bottom-px(44)-height,width,height,SWP_NOACTIVATE);
    }
    HRGN region=CreateRoundRectRgn(0,0,width+1,height+1,px(22),px(22));
    if(!SetWindowRgn(toastWindow,region,TRUE))DeleteObject(region);
    InvalidateRect(toastWindow,nullptr,FALSE);
    SetTimer(controlWindow,T_HIDE,TOAST_MS,nullptr);
}
void updateTray() {
    NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=controlWindow;data.uID=1;
    data.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;data.uCallbackMessage=WM_TRAY;
    data.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    wcscpy_s(data.szTip,connected?L"Xonar U1: 다이얼 제어 활성":L"Xonar U1: USB 연결 대기");
    Shell_NotifyIconW(NIM_ADD,&data);Shell_NotifyIconW(NIM_MODIFY,&data);
}
void refreshAudio(bool display) {
    AudioState state;
    if(readState(state)){desiredMute=state.mute;if(display)showToast(state);}
}

// Exact 17-byte Windows HID report: byte 0 is report ID 0, followed by the
// 16-byte payload used on macOS/Linux. No vendor audio driver is replaced.
bool outputReport(HANDLE device,BYTE command,BYTE length,BYTE a,BYTE b=0) {
    auto report=makeOutputReport(command,length,a,b);
    if(!HidD_SetOutputReport(device,report.data(),static_cast<ULONG>(report.size()))){logError(L"HID output",GetLastError());return false;}
    return true;
}
bool setLED(HANDLE device,bool muted) {
    // Mute: blue blink mode with 0 duty, red always on (duty > period).
    // Normal: blue steady, red off. Bit 7 enables nonstandard knob interrupts.
    if(muted) {
        return outputReport(device,0x13,2,0,100) && outputReport(device,0x11,2,101,100) && outputReport(device,2,1,0x9e);
    }
    return outputReport(device,2,1,0x8c);
}
std::wstring findDevice() {
    GUID guid;HidD_GetHidGuid(&guid);
    HDEVINFO set=SetupDiGetClassDevsW(&guid,nullptr,nullptr,DIGCF_PRESENT|DIGCF_DEVICEINTERFACE);
    if(set==INVALID_HANDLE_VALUE)return {};
    std::wstring result;unsigned matches=0;
    SP_DEVICE_INTERFACE_DATA iface{};iface.cbSize=sizeof(iface);
    for(DWORD index=0;SetupDiEnumDeviceInterfaces(set,nullptr,&guid,index,&iface);++index) {
        DWORD bytes=0;SetupDiGetDeviceInterfaceDetailW(set,&iface,nullptr,0,&bytes,nullptr);
        if(!bytes)continue;
        std::vector<BYTE> storage(bytes);
        auto* detail=reinterpret_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(storage.data());detail->cbSize=sizeof(*detail);
        if(!SetupDiGetDeviceInterfaceDetailW(set,&iface,detail,bytes,nullptr,nullptr))continue;
        Handle query(CreateFileW(detail->DevicePath,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
        if(query.value==INVALID_HANDLE_VALUE)continue;
        HIDD_ATTRIBUTES attr{};attr.Size=sizeof(attr);
        if(!HidD_GetAttributes(query.value,&attr) || attr.VendorID!=0x0b05 || (attr.ProductID!=0x1739 && attr.ProductID!=0x1743))continue;
        PHIDP_PREPARSED_DATA parsed=nullptr;HIDP_CAPS caps{};
        if(!HidD_GetPreparsedData(query.value,&parsed))continue;
        NTSTATUS status=HidP_GetCaps(parsed,&caps);HidD_FreePreparsedData(parsed);
        if(status!=HIDP_STATUS_SUCCESS || caps.UsagePage!=0x0c || caps.InputReportByteLength!=17 || caps.OutputReportByteLength!=17)continue;
        result=detail->DevicePath;++matches;
    }
    SetupDiDestroyDeviceInfoList(set);
    if(matches>1){log(L"Multiple Xonar U1 HID devices: connect only one.");return {};}
    return result;
}
void hidWorker() {
    while(WaitForSingleObject(stopEvent,0)!=WAIT_OBJECT_0) {
        std::wstring path=findDevice();
        if(path.empty()){if(WaitForSingleObject(stopEvent,2000)==WAIT_OBJECT_0)break;continue;}
        Handle device(CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr));
        if(device.value==INVALID_HANDLE_VALUE){logError(L"Open Xonar HID",GetLastError());WaitForSingleObject(stopEvent,2000);continue;}
        bool led=desiredMute.load();
        unsigned generation=resumeGeneration.load();
        if(!setLED(device.value,led)){WaitForSingleObject(stopEvent,2000);continue;}
        connected=true;PostMessageW(controlWindow,WM_CONNECTION,1,0);log(L"Xonar HID connected.");
        XonarDial decoder{-1,false};
        Handle event(CreateEventW(nullptr,TRUE,FALSE,nullptr));
        if(!event.value){logError(L"Create HID read event",GetLastError());break;}
        bool running=true;
        while(running) {
            BYTE report[17]{};OVERLAPPED operation{};operation.hEvent=event.value;ResetEvent(event.value);
            DWORD bytes=0;BOOL done=ReadFile(device.value,report,sizeof(report),&bytes,&operation);
            if(!done && GetLastError()!=ERROR_IO_PENDING)break;
            bool pending=!done;
            while(pending) {
                HANDLE waits[]={stopEvent,event.value};DWORD wait=WaitForMultipleObjects(2,waits,FALSE,100);
                if(wait==WAIT_OBJECT_0 || wait==WAIT_FAILED) {
                    CancelIoEx(device.value,&operation);GetOverlappedResult(device.value,&operation,&bytes,TRUE);running=false;break;
                }
                if(wait==WAIT_OBJECT_0+1) {running=GetOverlappedResult(device.value,&operation,&bytes,FALSE)!=FALSE;pending=false;}
                if(generation!=resumeGeneration.load()) {
                    if(pending){CancelIoEx(device.value,&operation);GetOverlappedResult(device.value,&operation,&bytes,TRUE);}
                    running=false;break;
                }
                bool mute=desiredMute.load();
                if(mute!=led) {if(!setLED(device.value,mute)){CancelIoEx(device.value,&operation);GetOverlappedResult(device.value,&operation,&bytes,TRUE);running=false;break;}led=mute;}
            }
            if(!running)break;
            if(bytes!=17 || report[0]!=0)continue;
            XonarDialEvent input=decodeWindowsReport(decoder,report,bytes);
            if(input.direction || input.clicked)PostMessageW(controlWindow,WM_DIAL,static_cast<WPARAM>(static_cast<INT_PTR>(input.direction)),input.clicked?1:0);
            bool mute=desiredMute.load();
            if(mute!=led){if(!setLED(device.value,mute))break;led=mute;}
        }
        connected=false;PostMessageW(controlWindow,WM_CONNECTION,0,0);log(L"Xonar HID disconnected; waiting for reconnect.");
        WaitForSingleObject(stopEvent,1000);
    }
}
LRESULT CALLBACK controlProc(HWND window,UINT message,WPARAM wp,LPARAM lp) {
    if(message==taskbarCreated && taskbarCreated){updateTray();return 0;}
    switch(message) {
    case WM_DIAL:
        pendingSteps=std::clamp(pendingSteps+static_cast<int>(static_cast<INT_PTR>(wp)),-128,128);
        pendingClick^=lp!=0;
        // Resetting an existing timer would delay indefinitely during rotation.
        if(!GetPropW(window,L"ApplyPending")){SetPropW(window,L"ApplyPending",reinterpret_cast<HANDLE>(1));SetTimer(window,T_APPLY,10,nullptr);}
        return 0;
    case WM_TIMER:
        if(wp==T_APPLY) {
            KillTimer(window,T_APPLY);RemovePropW(window,L"ApplyPending");
            int steps=pendingSteps;bool click=pendingClick;pendingSteps=0;pendingClick=false;
            if((steps || click) && changeAudio(steps,click)){
                refreshAudio(false);
                if(!refreshPending){refreshPending=true;SetTimer(window,T_REFRESH,35,nullptr);}
            }
        } else if(wp==T_REFRESH) {KillTimer(window,T_REFRESH);refreshPending=false;refreshAudio(true);}
        else if(wp==T_HIDE){KillTimer(window,T_HIDE);ShowWindow(toastWindow,SW_HIDE);}
        else if(wp==T_POLL)refreshAudio(false);
        return 0;
    case WM_CONNECTION:updateTray();return 0;
    case WM_TRAY:
        if(lp==WM_RBUTTONUP || lp==WM_CONTEXTMENU) {
            HMENU menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,ID_STATUS,L"현재 볼륨 표시");AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,ID_EXIT,L"종료");
            POINT point{};GetCursorPos(&point);SetForegroundWindow(window);
            UINT selected=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,point.x,point.y,0,window,nullptr);
            DestroyMenu(menu);PostMessageW(window,WM_NULL,0,0);
            if(selected==ID_EXIT)DestroyWindow(window);else if(selected==ID_STATUS)refreshAudio(true);
        }return 0;
    case WM_QUERYENDSESSION:return TRUE;
    case WM_POWERBROADCAST:
        if(wp==PBT_APMRESUMEAUTOMATIC || wp==PBT_APMRESUMESUSPEND)++resumeGeneration;
        return TRUE;
    case WM_ENDSESSION:if(wp){SetEvent(stopEvent);PostQuitMessage(0);}return 0;
    case WM_DESTROY:{NOTIFYICONDATAW data{};data.cbSize=sizeof(data);data.hWnd=window;data.uID=1;Shell_NotifyIconW(NIM_DELETE,&data);SetEvent(stopEvent);PostQuitMessage(0);return 0;}
    }
    return DefWindowProcW(window,message,wp,lp);
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR command,int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(command && std::wstring(command)==L"--quit") {
        HWND running=FindWindowW(L"XonarU1Controls",L"Xonar U1 Controls");
        if(running)PostMessageW(running,WM_CLOSE,0,0);
        return 0;
    }
    Handle singleton(CreateMutexW(nullptr,TRUE,L"Local\\XonarU1Controls"));
    if(!singleton.value || GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    PWSTR local=nullptr;
    if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&local))) {
        std::wstring folder=std::wstring(local)+L"\\Xonar U1";CoTaskMemFree(local);CreateDirectoryW(folder.c_str(),nullptr);logPath=folder+L"\\controls.log";
    }
    HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(com))return 1;
    HRESULT audio=CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,__uuidof(IMMDeviceEnumerator),reinterpret_cast<void**>(enumerator.put()));
    if(FAILED(audio)){logError(L"Create audio enumerator",static_cast<DWORD>(audio));CoUninitialize();return 1;}
    Gdiplus::GdiplusStartupInput graphicsInput;ULONG_PTR graphics=0;
    if(Gdiplus::GdiplusStartup(&graphics,&graphicsInput,nullptr)!=Gdiplus::Ok)return 1;
    WNDCLASSW klass{};klass.hInstance=instance;klass.lpfnWndProc=controlProc;klass.lpszClassName=L"XonarU1Controls";RegisterClassW(&klass);
    klass.lpfnWndProc=toastProc;klass.lpszClassName=L"XonarU1Toast";klass.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&klass);
    Handle stop(CreateEventW(nullptr,TRUE,FALSE,nullptr));stopEvent=stop.value;if(!stopEvent)return 1;
    controlWindow=CreateWindowExW(WS_EX_TOOLWINDOW,L"XonarU1Controls",L"Xonar U1 Controls",WS_OVERLAPPED,0,0,0,0,nullptr,nullptr,instance,nullptr);
    toastWindow=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT,L"XonarU1Toast",L"Xonar U1 volume",WS_POPUP,0,0,340,100,nullptr,nullptr,instance,nullptr);
    if(!controlWindow || !toastWindow)return 1;
    SetLayeredWindowAttributes(toastWindow,0,245,LWA_ALPHA);
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");updateTray();refreshAudio(false);
    SetTimer(controlWindow,T_POLL,250,nullptr);
    previewOnly=command && std::wstring(command)==L"--preview";
    std::thread worker;if(!previewOnly)worker=std::thread(hidWorker);else refreshAudio(true);
    log(L"Started. Default output volume/mute, bottom toast 2200ms, blue/red LED.");
    MSG message{};while(GetMessageW(&message,nullptr,0,0)>0){TranslateMessage(&message);DispatchMessageW(&message);}
    SetEvent(stopEvent);if(worker.joinable())worker.join();DestroyWindow(toastWindow);
    enumerator.put();Gdiplus::GdiplusShutdown(graphics);CoUninitialize();return 0;
}
