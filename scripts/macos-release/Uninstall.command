#!/bin/zsh
set -euo pipefail
label='local.xonar-u1.controls'
launchctl bootout "gui/$(id -u)/$label" >/dev/null 2>&1 || true
rm -f -- "$HOME/Library/LaunchAgents/$label.plist" "$HOME/Library/Application Support/Xonar U1/xonar"
rm -rf -- "$HOME/Library/Application Support/Xonar U1/Xonar U1 Controls.app"
print 'Xonar U1 자동 실행과 제어 프로그램을 제거했습니다.'
print 'macOS 기본 오디오 드라이버와 현재 출력 설정은 유지됩니다.'
if [[ -d "$HOME/Library/Application Support/Xonar U1/Xonar U1 Mic.app" ]]; then
    print '보정 마이크는 계속 동작합니다. 별도 제거는 Uninstall-Mic.command를 실행하세요.'
fi
read -r '?Enter 키를 누르면 닫습니다. '
