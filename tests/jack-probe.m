// SPDX-License-Identifier: GPL-3.0-or-later
// Read-only device investigation. Does not switch output or configure HID.
#define main xonar_cli_main
#include "../Sources/xonar.m"
#undef main
static unsigned reportCount;
static void probeReport(void *context, IOReturn result, void *sender, IOHIDReportType type, uint32_t reportID, uint8_t *report, CFIndex length) {
    (void)context;(void)sender;(void)type;
    printf("%.3f HID status=%08x id=%u bytes=",CFAbsoluteTimeGetCurrent(),result,reportID);
    for(CFIndex i=0;i<length;++i)printf("%02x%s",report[i],i+1<length?" ":"\n");
    fflush(stdout);++reportCount;
}
static void jackStatus(AudioDeviceID device) {
    const UInt32 selectors[]={kAudioDevicePropertyJackIsConnected,kAudioDevicePropertyDeviceIsAlive,kAudioDevicePropertyDataSource};
    const char *names[]={"jack-connected","device-alive","data-source"};
    for(unsigned i=0;i<3;++i) {
        AudioObjectPropertyAddress a=addr(selectors[i],kAudioObjectPropertyScopeOutput,0);
        UInt32 value=0,n=sizeof(value);
        if(!AudioObjectHasProperty(device,&a)){printf("%s: unavailable\n",names[i]);continue;}
        OSStatus status=AudioObjectGetPropertyData(device,&a,0,NULL,&n,&value);
        printf("%s: status=%d value=%u\n",names[i],status,value);
    }
    fflush(stdout);
}
int main(int argc,const char **argv){@autoreleasepool{
    io_service_t usb=findUSB();AudioDeviceID audio=findAudio(usb,kAudioObjectPropertyScopeOutput,NO);
    AudioUnit silent=NULL;RenderState renderState={.rate=48000,.audible=NO};
    if(argc==2 && !strcmp(argv[1],"--poll-active")) {
        AudioComponentDescription description={kAudioUnitType_Output,kAudioUnitSubType_HALOutput,kAudioUnitManufacturer_Apple,0,0};
        check(AudioComponentInstanceNew(AudioComponentFindNext(NULL,&description),&silent),"create silent output");
        check(AudioUnitSetProperty(silent,kAudioOutputUnitProperty_CurrentDevice,kAudioUnitScope_Global,0,&audio,sizeof(audio)),"bind silent output");
        AudioStreamBasicDescription format={.mSampleRate=48000,.mFormatID=kAudioFormatLinearPCM,.mFormatFlags=kAudioFormatFlagsNativeFloatPacked,.mBytesPerPacket=8,.mFramesPerPacket=1,.mBytesPerFrame=8,.mChannelsPerFrame=2,.mBitsPerChannel=32};
        atomic_init(&renderState.callbacks,0);atomic_init(&renderState.frames,0);
        AURenderCallbackStruct callback={render,&renderState};
        check(AudioUnitSetProperty(silent,kAudioUnitProperty_StreamFormat,kAudioUnitScope_Input,0,&format,sizeof(format)),"silent format");
        check(AudioUnitSetProperty(silent,kAudioUnitProperty_SetRenderCallback,kAudioUnitScope_Input,0,&callback,sizeof(callback)),"silent callback");
        check(AudioUnitInitialize(silent),"initialize silent output");check(AudioOutputUnitStart(silent),"start silent output");
        puts("Silent Xonar output stream active; system default output is not changed.");
    }
    printf("Probe Xonar output=%u. Existing dial service stays running.\n",audio);jackStatus(audio);
    IOHIDManagerRef manager=IOHIDManagerCreate(kCFAllocatorDefault,0);
    NSDictionary *match=@{@kIOHIDVendorIDKey:@(number(usb,CFSTR("idVendor"))),@kIOHIDProductIDKey:@(number(usb,CFSTR("idProduct"))),@kIOHIDLocationIDKey:@(number(usb,CFSTR("locationID")))};
    IOHIDManagerSetDeviceMatching(manager,(__bridge CFDictionaryRef)match);
    IOHIDManagerRegisterInputReportCallback(manager,probeReport,NULL);
    IOHIDManagerScheduleWithRunLoop(manager,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
    check(IOHIDManagerOpen(manager,0),"open read-only HID monitor");
    CFSetRef devices=IOHIDManagerCopyDevices(manager);
    printf("HID devices=%ld. Listening for 5 minutes.\n",devices?CFSetGetCount(devices):0L);fflush(stdout);
    if(argc==2 && !strcmp(argv[1],"--snapshot") && devices && CFSetGetCount(devices)==1) {
        IOHIDDeviceRef device;CFSetGetValues(devices,(const void**)&device);
        uint8_t report[16]={0};CFIndex length=sizeof(report);
        IOReturn result=IOHIDDeviceGetReport(device,kIOHIDReportTypeInput,0,report,&length);
        probeReport(NULL,result,NULL,kIOHIDReportTypeInput,0,report,length);
    } else {
        if(argc==2 && (!strcmp(argv[1],"--poll") || !strcmp(argv[1],"--poll-active")) && devices && CFSetGetCount(devices)==1) {
            IOHIDDeviceRef device;CFSetGetValues(devices,(const void**)&device);
            [NSTimer scheduledTimerWithTimeInterval:0.5 repeats:YES block:^(NSTimer *timer){
                (void)timer;uint8_t report[16]={0};CFIndex length=sizeof(report);
                IOReturn result=IOHIDDeviceGetReport(device,kIOHIDReportTypeInput,0,report,&length);
                probeReport(NULL,result,NULL,kIOHIDReportTypeInput,0,report,length);
            }];
        }
        CFRunLoopRunInMode(kCFRunLoopDefaultMode,300,false);
    }
    if(devices)CFRelease(devices);
    jackStatus(audio);printf("Reports received=%u\n",reportCount);
    IOHIDManagerClose(manager,0);IOHIDManagerUnscheduleFromRunLoop(manager,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);CFRelease(manager);IOObjectRelease(usb);
    if(silent){AudioOutputUnitStop(silent);AudioUnitUninitialize(silent);AudioComponentInstanceDispose(silent);}
    return 0;
}}
