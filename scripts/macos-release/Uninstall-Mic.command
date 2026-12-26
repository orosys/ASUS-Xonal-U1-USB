#!/bin/zsh
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
cd -- "${0:A:h}"
label='local.xonar-u1.mic'
support="$HOME/Library/Application Support/Xonar U1"
bundle="$support/Xonar U1 Mic.app"
driver='/Library/Audio/Plug-Ins/HAL/XonarU1Mic.driver'
domain="gui/$(id -u)"

if [[ ! -x ./xonar || ! -x ./MicDriver.command ]]; then
    print -u2 '압축을 푼 설치 폴더에서 실행하세요.'
    exit 1
fi
if ./xonar mic-status 2>/dev/null | grep -q 'default=yes'; then
    ./xonar use-input || print -u2 '시스템 설정 → 사운드 → 입력에서 다른 마이크를 선택하세요.'
fi
if launchctl print "$domain/$label" >/dev/null 2>&1; then
    launchctl bootout "$domain/$label"
fi
rm -f -- "$HOME/Library/LaunchAgents/$label.plist"
rm -rf -- "$bundle"
print '현재 사용자의 보정 마이크 서비스를 제거했습니다. 다이얼과 출력 설정은 유지됩니다.'
if ./xonar mic-boost 2>/dev/null | grep -q 'boost: on'; then
    if read -r 'reply?U1의 마이크 하드웨어 추가 증폭도 끌까요? [y/N] ' && [[ "$reply" == [yY] ]]; then
        ./xonar mic-boost off || print -u2 '추가 증폭 해제에 실패했습니다. U1의 마이크 소스를 확인하세요.'
    fi
fi
if [[ -d "$driver" ]]; then
    print '다른 계정에서도 보정 마이크를 사용한다면 시스템 플러그인을 유지하세요.'
    if read -r 'reply?모든 사용자의 Xonar U1 Mic 플러그인도 제거할까요? 관리자 인증이 필요합니다. [y/N] ' && [[ "$reply" == [yY] ]]; then
        ./MicDriver.command remove
        print '다음 재부팅 후 사운드 설정에서 보정 마이크가 사라집니다.'
    fi
fi
