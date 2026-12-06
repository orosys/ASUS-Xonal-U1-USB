Xonar U1 Controls — macOS

v0.0.1 — Experimental / 초기 실험 버전
배포 고지: RELEASE_NOTES.md / 서드파티 고지: THIRD_PARTY_NOTICES.md

설치: 압축을 해제한 폴더에서 Install.command를 실행하세요.
제거: Uninstall.command를 실행하세요.
Xcode, Python, 관리자 권한 없이 설치할 수 있습니다.
macOS 14 이상, Apple Silicon 및 Intel Mac용 Universal 실행 파일입니다.
실제 장치 검증은 macOS 26.6.2 / Apple Silicon에서 진행했습니다.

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
