Xonar U1 Controls — macOS

macOS v0.0.3 — 실험적 버전
배포 고지: RELEASE_NOTES.md / 서드파티 고지: THIRD_PARTY_NOTICES.md

압축을 모두 푼 뒤 필요한 기능을 선택해 설치하세요. Xcode와 Python은 필요 없습니다.
다이얼 설치는 Install.command, 제거는 Uninstall.command를 실행합니다. 관리자 권한이 필요 없습니다.
보정 마이크 설치는 Install-Mic.command, 제거는 Uninstall-Mic.command를 실행합니다.
macOS 14 이상, Apple Silicon 및 Intel Mac용 Universal 실행 파일입니다.
Apple Silicon에서 다이얼은 macOS 26.6.2, 보정 마이크는 27.2.1로 확인했습니다.

보정 마이크 (선택 설치, 관리자 인증 및 마이크 권한 필요)
1. 동봉 마이크를 U1 마이크 입력에 연결합니다. 오디오 MIDI 설정에서 U1 입력을
   48,000Hz로, 사운드 설정에서 USB Advanced Audio Device의 소스를 Microphone으로 맞춥니다.
2. Install-Mic.command를 실행하고 관리자 인증을 합니다. 오디오 서비스 재시작 안내가
   나타나면 통화와 재생이 잠시 중단되어도 될 때 y를 입력하세요. 또는 재부팅 후 다시 실행합니다.
3. Xonar U1 Mic의 마이크 접근을 허용하세요. 기준 설정 적용에 y를 입력하면 U1의
   Microphone 입력 음량을 100%로 맞추고 Xonar U1 Mic를 기본 입력으로 지정합니다.
   입력이 음소거되어 있다면 직접 해제합니다. 스피커 음량과 출력 선택은 그대로 둡니다.
4. 시스템 설정 → 사운드 → 입력에서 Xonar U1 Mic의 입력 음량은 100%부터 시작하고
   필요하면 내리세요. 자체 마이크 설정이 있는 앱에서도 Xonar U1 Mic를 선택하세요.

사용자 로그인 후 보정 서비스가 대기하다가 앱에서 입력을 열면 처리합니다.
음소거 시 또는 사용을 마치면 캡처를 중지합니다. 음성은 메모리에서 처리하고 저장·전송하지 않습니다.
하드웨어 증폭은 원본 U1 입력에도 적용됩니다. 제거 시 증폭 해제와 시스템 플러그인 제거를
각각 선택할 수 있습니다. 다른 사용자도 보정 입력을 사용한다면 플러그인을 유지하세요.
제거 후 플러그인은 다음 재부팅 때 목록에서 사라집니다. U1의 입력 음량은 직접 조절하세요.
상태 로그는 ~/Library/Application Support/Xonar U1/mic.log에 있습니다.
추가 설명은 Source/README.md, 측정 결과는 Source/docs/microphone-investigation.md에 있습니다.

다이얼과 LED

다이얼: 현재 기본 출력 장치의 볼륨 조절 (기본 1dB 단위).
짧게 클릭: 현재 기본 출력의 음소거/해제.
화면 하단 토스트: 상태 표시, 마지막 조작 2.2초 후 숨김.
LED: 평상시 파랑, 현재 기본 출력이 음소거되면 빨강.
로그인 시 자동 실행, USB 재연결 시 자동 재시도합니다.
설치는 기본 출력 장치나 현재 볼륨을 변경하지 않습니다.

설치 위치: ~/Library/Application Support/Xonar U1/xonar
자동 실행: ~/Library/LaunchAgents/local.xonar-u1.controls.plist
커널 드라이버가 아닌 사용자 계정의 백그라운드 서비스입니다.
오디오 재생은 macOS 기본 USB 오디오 드라이버를 사용합니다.
출력 장치가 음량/음소거 제어를 제공해야 합니다.
Dolby 효과와 임의 RGB 색상 지정은 지원하지 않습니다.

이 패키지는 Apple Developer ID 서명/공증을 하지 않았습니다.
출처에 따른 macOS 실행 제한이 적용될 수 있습니다.

GPL-3.0-or-later. LICENSE와 Source에 라이선스 및 전체 빌드 소스가 포함되어 있습니다.
프로토콜 출처: https://github.com/giuse/asus-xonar-u1-utils
Copyright 2012–2013 Alessandro Pignotti, 2015 edits Giuseppe Cuccu.
macOS 이식/변경: 2026-10-18.

macOS 추가 감쇠 (2026-12-05 개발 수정)
- U1 이어폰 출력에 -24dB 추가 감쇠 옵션 (기본 꺼짐). 다른 출력은 영향받지 않습니다.
- macOS 14.2 이상에서 시스템 오디오 녹음 권한을 허용해야 합니다.
- 오디오는 메모리에서 감쇠 후 재생하며 저장/전송하지 않습니다.
- 적용 중 다이얼 토스트에 이어폰 -24 dB가 표시됩니다.
- 권한 거부/서비스 종료 시 추가 감쇠는 적용되지 않습니다.
- 로그: ~/Library/Application Support/Xonar U1/controls.log
- 조정: "$HOME/Library/Application Support/Xonar U1/xonar" headphone-gain -36
- 0은 추가 감쇠 끄기, -24는 권장 시작값, -36은 더 작은 소리입니다.
