# Xonar U1 Controls — Windows 11

**v0.0.1 · Experimental** — 2026-10-19 사용자 보유 Windows 11 PC에서 기존 기능 전체 정상 동작 확인.

Xonar U1 본체 다이얼과 클릭을 Windows 11에서 사용하는 백그라운드 제어 프로그램입니다.
오디오 재생·녹음은 Windows 기본 USB Audio 드라이버가 담당합니다. 이 프로그램은 별도 커널 드라이버나 ASUS 공식 드라이버가 아닙니다.

## 포함 기능

- 다이얼 회전: **현재 Windows 기본 재생 출력**의 음량을 조절합니다. 출력을 바꾸면 새 출력을 따라갑니다.
- 작은 증가가 반올림되어 사라지지 않도록 기본 1dB 단위로 조절하며, 장치의 최소 간격이 더 크면 그 간격을 사용합니다.
- 클릭: 현재 출력의 음소거·해제.
- 토스트: 포인터가 있는 모니터의 하단 중앙에 볼륨 퍼센트·출력 이름·음소거를 표시합니다. 마지막 조작 후 **2.2초** 뒤 사라지며 포커스를 빼앗지 않습니다.
- LED: 평상시 파란색 고정, 현재 기본 출력이 음소거되면 빨간색 고정. Windows에서 음소거 상태를 바꾸거나 출력을 전환해도 주기적으로 동기화합니다.
- 로그인 시 자동 실행, USB 재연결 시 자동 감지, 절전 복귀 시 재연결 시도.
- 트레이 아이콘 우클릭: 현재 볼륨 표시 또는 종료.

## 설치

1. ZIP 전체를 Windows PC의 폴더에 압축 해제합니다.
2. Xonar U1을 USB에 연결합니다.
3. `install.cmd`를 실행합니다. 관리자 권한은 필요하지 않습니다.
4. Windows 설정 → 시스템 → 소리에서 사용할 기본 출력 장치를 선택합니다.

설치기는 PC에 맞는 **x64 또는 ARM64** 실행 파일을 선택합니다. .NET이나 Visual C++ 런타임의 별도 설치는 필요하지 않습니다.
실행 파일은 코드 서명하지 않았으므로 Windows SmartScreen 또는 조직 정책에 따라 실행이 제한될 수 있습니다.
현재 사용자 계정으로 로그인한 뒤 자동 실행되며 로그인 화면에서는 동작하지 않습니다.
트레이에서 종료했다면 시작 메뉴의 `Xonar U1 Controls`로 다시 실행하거나 다음 로그인 때 자동 실행됩니다.

설치 위치: `%LOCALAPPDATA%\Programs\Xonar U1 Controls\XonarU1Controls.exe`

자동 실행: `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`의 `XonarU1Controls` 항목.

기록: `%LOCALAPPDATA%\Xonar U1\controls.log` (크기 제한 및 이전 로그 교체).

설치 없이 실행하려면 해당 PC 아키텍처의 EXE를 직접 실행하세요. 이 경우 자동 실행은 등록되지 않습니다.
`XonarU1Controls-x64.exe --preview`는 USB 입력 없이 현재 출력 상태 토스트를 표시하고 트레이에 남습니다. 종료는 트레이 메뉴를 사용합니다.

## 제거

압축 해제한 폴더의 `uninstall.cmd`를 실행합니다. 자동 실행과 설치 실행 파일을 제거하며 오디오 드라이버나 진단 로그는 삭제하지 않습니다.
설치 폴더의 `uninstall.ps1`은 제거 후에도 남을 수 있으며 필요하면 폴더를 직접 삭제해도 됩니다.

## 호환 범위와 검증 상태

- Windows 11 x64/ARM64용 EXE의 크로스 빌드 및 링크를 완료했습니다. DLL 의존성은 Windows 시스템 구성요소입니다.
- HID report ID/길이, 양방향 회전, 클릭/홀드/해제, 잘못된 입력, LED 명령의 자동 테스트를 macOS 호스트에서 통과했습니다.
- 최초 배포 당시에는 Windows 실기기 미검증이었으며, **2026-10-19 사용자가 Windows 11에서 기존 기능 전체가 정상 동작함을 확인했습니다.** 확인한 PC의 세부 빌드·아키텍처 정보는 수집하지 않았으므로 모든 x64·ARM64 환경의 검증을 의미하지 않습니다.
- 지원 USB ID: `0b05:1739`, `0b05:1743`. 실제 프로토콜을 확인한 장치는 `1743`입니다. 동시에 하나만 연결해 사용하세요.
- LED 색은 파랑/빨강 두 채널만 제어합니다. RGB 색상 선택이나 Dolby 효과는 구현하지 않았습니다.
- 독점 모드로 재생하는 앱이나 자체 음량을 사용하는 앱은 Windows 기본 출력 음량을 그대로 따르지 않을 수 있습니다.
- 기존 ASUS 드라이버가 장치의 기본 오디오 인식을 방해하면 이 프로그램만으로 재생 문제를 해결할 수 없습니다. 장치 관리자에서 드라이버 공급자·오류 코드를 확인해야 합니다. 이 설치기는 기존 드라이버를 강제로 삭제하거나 교체하지 않습니다.

## Windows에서 소스 빌드

소스는 ZIP의 `Source` 폴더에 포함되어 있습니다. Visual Studio 2022 이상에서 C++ 데스크톱 개발 도구, Windows SDK, CMake가 필요합니다.

개발자 PowerShell에서:

```powershell
.\Source\windows\scripts\build.ps1 -Architecture x64
# 또는
.\Source\windows\scripts\build.ps1 -Architecture ARM64
```

완성 EXE는 `Source\windows\dist`에 생성됩니다.

## Windows PC에서 확인할 항목

설치 후 다이얼을 천천히 양방향으로 돌려 음량 변화를 확인하고, 두 번 클릭하여 음소거·해제가 되는지 확인하세요.
이어서 다른 기본 출력을 선택하고 같은 조작을 반복하세요. 토스트가 바뀐 출력 이름을 표시하고 약 2.2초 후 사라져야 합니다.
음소거 시 빨강, 해제 시 파랑 LED를 확인하고, USB 재연결과 재로그인 후에도 제어가 동작하는지 확인하세요.
문제가 있으면 위 로그와 장치 관리자에 표시되는 USB ID·드라이버 공급자·오류 코드로 원인을 좁힐 수 있습니다.

## 라이선스 및 근거

GPL-3.0-or-later. 전체 소스와 라이선스를 함께 제공합니다.
Windows 정적 런타임의 별도 저작권·라이선스는 패키지의 `THIRD_PARTY_NOTICES.md`와 `third_party/licenses/`에 포함되어 있습니다. 배포 제한과 서명·검증 범위는 `RELEASE_NOTES.md`를 함께 확인하세요.
Xonar HID 활성화, Gray-code 회전 및 LED 프로토콜은 [xonard/asus-xonar-u1-utils](https://github.com/giuse/asus-xonar-u1-utils)에 기반합니다.
Copyright 2012–2013 Alessandro Pignotti, 2015 edits Giuseppe Cuccu. Windows 이식·수정: 2026-10-18.

- [Microsoft USB Audio 기본 드라이버](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/usb-audio-class-system-driver--usbaudio-sys-)
- [Microsoft IAudioEndpointVolume](https://learn.microsoft.com/en-us/windows/win32/api/endpointvolume/nn-endpointvolume-iaudioendpointvolume)
- [Microsoft HID API](https://learn.microsoft.com/en-us/windows-hardware/drivers/hid/introduction-to-hid-concepts)
