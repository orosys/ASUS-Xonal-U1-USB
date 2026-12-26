# ASUS Xonar U1 USB Controls

**macOS 0.0.3 · Windows 11 0.0.1 · 실험적 버전** — [최초 릴리스 v0.0.1](https://github.com/orosys/ASUS-Xonal-U1-USB/releases/tag/v0.0.1) · [배포 고지](RELEASE_NOTES.md) · [보안 및 서명 상태](SECURITY.md)

ASUS Xonar U1 USB Audio Station의 다이얼·클릭·LED를 **macOS와 Windows 11**에서 사용하기 위한 제어 프로그램입니다.

오디오 재생·녹음은 운영체제의 기본 USB 오디오 드라이버가 담당합니다. 이 프로젝트는 Xonar의 비표준 HID 입력을 활성화하고 현재 기본 출력의 볼륨·음소거와 연결하는 백그라운드 프로그램입니다. ASUS 공식 드라이버나 커널 드라이버는 아닙니다.

## 설치 파일

저장소 루트의 설치본은 같은 폴더의 [SHA256SUMS.txt](SHA256SUMS.txt)로 검증할 수 있습니다.

| 운영체제 | 설치 파일 | 설치 방법 |
| --- | --- | --- |
| macOS | [XonarU1-macOS.zip](XonarU1-macOS.zip) | 다이얼은 `Install.command`, [보정 마이크](#macos-보정-마이크)는 `Install-Mic.command` 실행 |
| Windows 11 | [XonarU1-Windows11.zip](XonarU1-Windows11.zip) | ZIP 전체 압축 해제 후 `install.cmd` 실행 |

Mac은 macOS 14 이상을 대상으로 하며 Apple Silicon·Intel Universal 실행 파일을 제공합니다. ZIP 설치에 Xcode·Python은 필요 없습니다. 다이얼은 일반 계정으로 설치할 수 있고, 선택 기능인 보정 마이크는 관리자 인증과 마이크 권한이 필요합니다. Windows는 x64·ARM64 실행 파일을 포함하며 설치기가 PC에 맞춰 선택합니다. 별도 .NET이나 관리자 권한이 필요하지 않습니다.

두 패키지는 Developer ID 공증 또는 Windows 코드 서명을 하지 않았으므로 OS·조직 정책에 따라 실행이 제한될 수 있습니다.

## 기능

- **다이얼 회전:** 현재 기본 출력의 볼륨을 조절합니다. 다른 스피커·헤드폰을 기본 출력으로 선택해도 따라갑니다.
- **짧게 클릭:** 현재 기본 출력의 음소거·해제를 전환합니다.
- **세밀한 조절:** 기본적으로 회전 상태 전환마다 1dB씩 조절합니다. 작은 비율 증가가 반올림되어 느린 회전이 무시되던 문제를 피합니다. 장치 지원에 따라 비율 또는 OS 단계 제어로 대체합니다.
- **하단 토스트:** 볼륨 퍼센트·출력 이름·음소거 상태를 표시합니다. 연속 조작 시 갱신하고 마지막 조작 후 **2.2초** 뒤 닫습니다. 포커스를 빼앗지 않습니다.
- **LED:** 평상시 파랑, 현재 기본 출력이 음소거되면 빨강으로 표시합니다. OS에서 음소거하거나 출력을 전환해도 동기화합니다.
- **자동 실행:** 현재 사용자 계정으로 로그인하면 시작하고 USB 재연결을 감지해 다시 초기화합니다.
- **보정 마이크(macOS 선택 설치)** 동봉 마이크의 약한 신호를 증폭하고 음색을 조정해 `Xonar U1 Mic`라는 별도 입력을 제공합니다.

LED는 파랑·빨강 두 채널을 제어합니다. 임의 RGB 색상 지정, Dolby 효과, ASUS 효과 패널, 길게 클릭의 별도 기능은 구현하지 않았습니다.

이어폰 잭 삽입·제거에 따른 자동 출력 전환도 현재 제공하지 않습니다. 2026-10-19 실제 U1에서 표준 API·HID 이벤트·상태 직접 읽기로 삽입 신호를 찾지 못했습니다. [조사 결과와 재현 방법](docs/jack-detection-investigation.md)을 참고하세요.

## macOS 개발 수정 (2026-12-05)

- 다이얼의 dB 조절량을 누적하여 하드웨어 반올림 때문에 같은 음량에 머무는 경우를 보완했습니다. dB 쓰기 실패 시 스칼라 제어로 재시도합니다.
- U1 이어폰 출력에 **−24dB 추가 감쇠 옵션**을 준비했습니다. 기본은 꺼짐(`0`)이며 권한 허용 후 활성화합니다. 기존 하드웨어 범위 −37~0dB에 더해 낮은 음량을 확보합니다. 시스템 볼륨 %는 그대로이며, 적용 중 토스트에 `이어폰 -24 dB`가 표시됩니다.
- 추가 감쇠는 **macOS 14.2 이상**과 **시스템 오디오 녹음 권한**이 필요합니다. U1으로 보내는 소리를 메모리에서 줄여 같은 U1으로 재생하며, 저장·전송하거나 마이크를 녹음하지 않습니다. 다른 출력은 감쇠하지 않습니다. [Apple Core Audio taps 설명](https://developer.apple.com/documentation/coreaudio/capturing-system-audio-with-core-audio-taps).
- 권한을 거부하거나 처리 시작에 실패하면 기존 하드웨어 볼륨 제어만 유지됩니다. 서비스 종료·충돌 시에도 추가 감쇠는 해제되므로 영구적인 하드웨어 출력 제한은 아닙니다.
- 감쇠 계산·스테레오 버퍼 처리는 자동 테스트를 통과했습니다. 실제 감쇠 오디오 경로는 권한 허용 후 실물 검증이 필요합니다.
- 설치 시 권한 창을 허용하세요. 허용 후에도 적용 표시가 없으면 설치 프로그램을 다시 실행하세요. 로그는 `~/Library/Application Support/Xonar U1/controls.log`입니다.

추가 감쇠 설정은 다음과 같이 변경합니다. `-36`은 권장 시작값 `-24`보다 12dB 더 작으며 `0`은 추가 처리를 끕니다. 실행 중인 서비스에도 적용됩니다.

```sh
./build/xonar headphone-gain -36
./build/xonar headphone-gain -24  # 추가 감쇠 켜기
./build/xonar headphone-gain 0    # 추가 감쇠 끄기
```

저장소 루트의 macOS 0.0.3 설치본에 이 변경과 마이크 입력 진단 명령이 포함됩니다.

## macOS 사용

`Install.command`로 설치하면 현재 출력 장치와 볼륨을 변경하지 않고 자동 실행 서비스를 등록합니다. 재부팅 후 로그인하면 시작하며 로그인 전에는 동작하지 않습니다. USB 재연결 시 약 10초 안에 다시 시도합니다.

설치 위치:

```text
~/Library/Application Support/Xonar U1/xonar
~/Library/LaunchAgents/local.xonar-u1.controls.plist
```

제거하려면 패키지의 `Uninstall.command`를 실행하세요. macOS 기본 오디오 드라이버와 현재 출력 설정은 유지됩니다.

소스 폴더의 `Xonar U1.command`는 개발용 도구입니다. 패키지 설치 파일과 달리 Xonar를 기본 출력으로 지정하고 볼륨을 25%로 설정합니다.

### macOS 보정 마이크

동봉 마이크를 U1의 마이크/라인 입력에 꽂은 뒤 사용하세요. macOS의 원래 U1 입력은 그대로 남습니다. 보정 기능은 다이얼 프로그램과 독립적으로 설치할 수 있습니다.

1. **오디오 MIDI 설정**에서 U1의 입력 포맷을 48,000Hz로 맞춥니다. 사운드 설정에서 `USB Advanced Audio Device: Microphone`이 음소거되어 있지 않은지 확인합니다.
2. 압축을 푼 폴더에서 **`Install-Mic.command`**를 실행하고 플러그인 설치를 인증합니다. 오디오 서비스 재시작 안내가 나오면 통화·재생 중단이 가능한 때에만 `y`를 입력합니다. 나중에 진행하려면 재부팅 후 설치 파일을 다시 실행합니다.
3. **Xonar U1 Mic**의 마이크 접근을 허용합니다. 보정 설정 적용에 `y`를 입력하면 U1의 마이크 소스를 선택하고 입력 음량을 100%로 맞춘 다음 보정 마이크를 기본 입력으로 지정합니다. 음소거는 자동 해제하지 않습니다.
4. **시스템 설정 → 사운드 → 입력**에서 **Xonar U1 Mic**를 선택하고 음량 100%에서 시작합니다. 너무 크면 이 입력의 슬라이더를 내리세요. 통화·녹음 앱에 별도 입력 설정이 있으면 같은 이름을 선택합니다.

설정은 압축을 푼 폴더의 터미널에서도 적용할 수 있습니다.

```sh
./xonar input-source mic
./xonar input-volume 100
./xonar use-mic
./xonar mic-status         # default=yes이면 보정 마이크가 기본 입력
./xonar mic-boost          # 1743의 하드웨어 추가 증폭 확인
```

로그인하면 사용자별 서비스가 시작됩니다. 앱에서 보정 입력을 열면 U1의 두 채널을 모노로 합쳐 저역 잡음과 음색을 보정하고 큰 피크를 제한합니다. 앱이 입력을 닫거나 보정 입력을 음소거하면 U1 캡처를 멈춥니다. 마이크 신호는 메모리에서 처리하며 이 서비스는 오디오를 저장하거나 외부로 전송하지 않습니다. 다른 마이크로 자동 전환하지 않습니다.

실물 `0b05:1743`에서는 보정 시작 시 하드웨어 추가 증폭을 켜고 7.6dB의 소프트웨어 증폭과 주파수 보정을 적용합니다. 추가 증폭은 원래 U1 입력에도 영향을 주며 사용이 끝나도 유지될 수 있습니다. 하드웨어 증폭이 확인되지 않으면 16.6dB로 소프트웨어 보정을 시도합니다. 측정 결과는 [동봉 마이크와 Mac Studio 입력 비교](docs/microphone-investigation.md#mac-studio-입력과-비교한-보정-결과)에 있습니다.

소리가 없으면 U1 연결, Microphone 소스, 48kHz 포맷, 두 입력의 음소거·음량과 **개인정보 보호 및 보안 → 마이크** 권한을 확인하세요. 상태 로그는 `~/Library/Application Support/Xonar U1/mic.log`입니다. `mic-status`는 가상 장치의 등록과 사용 상태를 표시하며 실제 신호 유무는 사운드 설정의 입력 레벨로 확인합니다.

**제거**하려면 `Uninstall-Mic.command`를 실행하세요. 보정 마이크가 기본 입력이면 연결된 U1 원본 입력으로 전환을 시도합니다. 하드웨어 추가 증폭 해제와 모든 사용자용 플러그인 제거는 각각 선택할 수 있습니다. 원래 U1 입력 음량은 직접 조절하세요. 플러그인 제거 후 다음 재부팅 때 장치 목록에서 사라집니다.

### macOS 마이크 입력 진단

마이크/라인 입력은 출력 음량과 별도입니다. 다이얼이나 음소거 클릭은 마이크 설정을 변경하지 않습니다. 아래 명령은 **보정 전 U1 입력**을 대상으로 합니다. 보정 마이크가 기본 입력일 때도 `input-status`에는 `Default input: another device`가 표시됩니다.

```sh
./build/xonar input-status        # 기본 입력, 입력 소스, 입력 음량·음소거 조회
./build/xonar use-input           # U1을 기본 입력으로 선택
./build/xonar input-source mic    # 마이크 선택 (line/spdif도 지원, 장치 API 지원 필요)
./build/xonar input-mute off
./build/xonar input-volume 75     # 원본 진단용 예시. 보정 기준은 100%
./build/xonar input-meter 10      # 1~60초 동안 두 채널 피크만 측정
```

레벨 측정은 마이크 권한이 필요할 수 있습니다. 오디오는 파일로 저장하거나 출력 장치로 재생하지 않습니다. 측정 중 마이크에 말해서 수치 변화를 확인하세요. 2026-12-10 확인 장치의 마이크 게인 범위는 −16~+11dB입니다. 입력 소스는 Microphone, External Line Connector, External SPDIF Interface로 표시됩니다. macOS가 소스 변경을 거절하면 명령이 오류를 표시합니다.

입력 음량·음소거·소스가 정상인데 레벨이 계속 무음에 머물면 U1의 USB를 뺐다가 다시 연결해 보세요. 실제 장치 한 대에서 재연결 후 동봉 마이크의 좌우 채널 모두 외부 시험음을 수신했습니다. 같은 장치에서도 앞선 재연결 시도에서는 무음이 지속됐습니다. [마이크 무신호 조사와 재연결 전후 측정 결과](docs/microphone-investigation.md)

## Windows 11 사용

ZIP 전체를 압축 해제하고 `install.cmd`를 실행하세요. Windows 설정 → 시스템 → 소리에서 사용할 기본 출력을 선택하면 됩니다.

```text
설치: %LOCALAPPDATA%\Programs\Xonar U1 Controls\XonarU1Controls.exe
자동 실행: HKCU\Software\Microsoft\Windows\CurrentVersion\Run 의 XonarU1Controls 항목
로그: %LOCALAPPDATA%\Xonar U1\controls.log
```

트레이 아이콘 우클릭으로 현재 볼륨을 표시하거나 종료합니다. 종료 후에는 시작 메뉴의 `Xonar U1 Controls`로 다시 실행할 수 있습니다. 다음 로그인 때도 자동 시작합니다.

제거는 패키지의 `uninstall.cmd`를 실행하세요. 기존 오디오 드라이버와 진단 로그는 유지합니다. 기존 ASUS 드라이버가 기본 오디오 인식을 방해한다면 이 프로그램만으로 해결할 수 없으며 설치기가 강제로 드라이버를 교체하지 않습니다.

자세한 내용은 [Windows 설명서](windows/README-Windows.md)를 참고하세요.

## 호환 범위와 검증 상태

| 항목 | 상태 |
| --- | --- |
| Xonar U1 `0b05:1743` | Mac에 연결된 실제 장치에서 프로토콜 확인 |
| Xonar U1 `0b05:1739` | 지원 ID 포함, 해당 리비전 실물 미검증 |
| macOS 26.6.2 / Apple Silicon | 실제 재생 청취, 다이얼 양방향·클릭 음소거 사용자 확인 |
| Xonar·Audioengine 2+ 출력 전환 | 느린 개별 증가·감소 및 음소거 통합 테스트 통과 |
| Mac 토스트 | 표시·갱신·자동 숨김·포커스 테스트 통과 |
| Mac LED | 사용자 동작 확인 |
| macOS 27.2.1 / Apple Silicon | U1 1743과 동봉 마이크에서 보정 입력 실측, Windows 마이크 미검증 |
| Intel Mac | Universal 빌드 포함, 실기기 미검증 |
| Windows 11 x64·ARM64 | 두 아키텍처 빌드·링크 및 HID 프로토콜 테스트 통과 |
| Windows 11 사용자 보유 PC | 2026-10-19 사용자 보고로 기존 기능 전체 정상 동작 확인. 모든 Windows 빌드·아키텍처 조합을 검증한 것은 아님 |

Mac에서 장치는 `USB Advanced Audio Device`라는 이름으로 표시됩니다. USB 디스크립터상 입·출력은 16비트 스테레오 PCM, 8/16/44.1/48 kHz입니다. 동봉 마이크는 USB 재연결 후 입력 음량 75%에서 말소리에 반응했습니다. 최초 무신호의 원인과 광출력의 실제 신호는 미확인입니다.

한 번에 하나의 Xonar U1을 연결하세요. macOS의 고정 음량 HDMI/DisplayPort처럼 음량·음소거 제어가 없는 출력에는 별도 소프트웨어 볼륨을 구현하지 않았습니다. 독점 모드나 앱 자체 음량 설정에 따라 재생 앱이 기본 출력 음량을 따르지 않을 수 있습니다.

## 소스 빌드와 테스트

### macOS

Xcode 또는 Command Line Tools가 필요합니다.

```sh
make
make check-mic             # 가상 입력, 볼륨, 음소거, 필터, 피크 제한 테스트
make mac-package           # macOS Universal ZIP과 체크섬 생성 (Python 3 필요)
make check                 # 디코더, 장치 조회, 2초 무음 출력
make check-toast           # 오디오 설정을 바꾸지 않는 UI 테스트
make check-routing         # Xonar·Audioengine 실물 출력 전환 테스트
```

`check-routing`은 서비스를 잠깐 정지하고 출력·음량·음소거를 변경해 검사한 뒤 설정과 서비스를 복원합니다. 느린 회전은 300ms 간격의 개별 입력으로 검사합니다.

```sh
python3 scripts/controls-service.py install
python3 scripts/controls-service.py status
python3 scripts/controls-service.py uninstall
./build/xonar status
./build/xonar tone          # Xonar에 작은 테스트음 재생
./build/xonar volume 25     # Xonar 자체 볼륨 설정
./build/xonar mute off
./build/xonar toast-preview
```

`./build/xonar digital on|off`는 전용 USB 명령을 사용하는 **실험적 광출력 스위치**입니다. 물리적 광 신호는 미검증이며 재연결 후 설정 유지를 보장하지 않습니다.

### Windows

Visual Studio의 C++ 데스크톱 개발 도구, Windows SDK, CMake를 설치한 개발자 PowerShell에서:

```powershell
.\windows\scripts\build.ps1 -Architecture x64
.\windows\scripts\build.ps1 -Architecture ARM64
```

완성 EXE는 `windows/dist`에 생성됩니다. 배포 ZIP에도 빌드 소스와 라이선스가 포함됩니다.

플랫폼 독립 HID 테스트:

```sh
c++ -std=c++17 windows/tests/protocol.cpp -o test-protocol
./test-protocol
```

## 라이선스 및 참고 자료

**GPL-3.0-or-later**. [LICENSE](LICENSE)에 전체 라이선스가 있습니다.

Windows 실행 파일에 포함된 정적 런타임의 별도 라이선스·저작권 고지는 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)와 `third_party/licenses/`에 있습니다. 이 고지는 설치 패키지에도 포함됩니다.

Xonar HID 활성화·Gray-code 회전·버튼·LED 프로토콜은 [xonard / asus-xonar-u1-utils](https://github.com/giuse/asus-xonar-u1-utils)에 기반합니다. Copyright 2012–2013 Alessandro Pignotti, 2015 edits Giuseppe Cuccu. macOS·Windows 이식 및 수정: 2026-10-18.

- [Linux ALSA Xonar U1/U3 mixer quirks](https://github.com/torvalds/linux/blob/v6.6/sound/usb/mixer_quirks.c): USB ID 및 광출력 명령 참고.
- [Microsoft USB Audio 기본 드라이버](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/usb-audio-class-system-driver--usbaudio-sys-)
- [Microsoft IAudioEndpointVolume](https://learn.microsoft.com/en-us/windows/win32/api/endpointvolume/nn-endpointvolume-iaudioendpointvolume)

ASUS와 무관한 커뮤니티 프로젝트입니다.
