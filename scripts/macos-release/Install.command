#!/bin/zsh
set -euo pipefail
cd -- "${0:A:h}"
label='local.xonar-u1.controls'
domain="gui/$(id -u)"
support="$HOME/Library/Application Support/Xonar U1"
plist="$HOME/Library/LaunchAgents/$label.plist"
mkdir -p -- "$support" "$HOME/Library/LaunchAgents" "$HOME/Library/Caches"
launchctl bootout "$domain/$label" >/dev/null 2>&1 || true
bundle="$support/Xonar U1 Controls.app"
executable="$bundle/Contents/MacOS/xonar"
mkdir -p -- "$bundle/Contents/MacOS"
cp -- XonarInfo.plist "$bundle/Contents/Info.plist"
cp -- xonar "$executable.new"
chmod 755 "$executable.new"
mv -f -- "$executable.new" "$executable"
codesign --force --sign - --identifier "$label" "$bundle"
rm -f -- "$support/xonar"
ln -s -- "$executable" "$support/xonar"
cp -- LICENSE README-Mac.txt "$support/"
for notice in THIRD_PARTY_NOTICES.md RELEASE_NOTES.md SECURITY.md VERSION; do
    cp -- "$notice" "$support/"
done
mkdir -p -- "$support/third_party"
cp -R -- third_party/. "$support/third_party/"
temporary_plist=$(mktemp)
trap 'rm -f -- "$temporary_plist"' EXIT
plutil -create xml1 "$temporary_plist"
plutil -insert Label -string "$label" "$temporary_plist"
plutil -insert ProgramArguments -xml '<array/>' "$temporary_plist"
plutil -insert ProgramArguments.0 -string "$executable" "$temporary_plist"
plutil -insert ProgramArguments.1 -string controls "$temporary_plist"
plutil -insert RunAtLoad -bool YES "$temporary_plist"
plutil -insert KeepAlive -bool YES "$temporary_plist"
plutil -insert ThrottleInterval -integer 10 "$temporary_plist"
plutil -insert ProcessType -string Interactive "$temporary_plist"
plutil -insert StandardOutPath -string /dev/null "$temporary_plist"
plutil -insert StandardErrorPath -string "$support/controls.log" "$temporary_plist"
cp -- "$temporary_plist" "$plist"
installed=false
for attempt in {1..20}; do
    if launchctl bootstrap "$domain" "$plist" >/dev/null 2>&1; then
        installed=true
        break
    fi
    sleep 0.25
done
if [[ "$installed" != true ]]; then
    print -u2 '자동 실행 서비스 등록에 실패했습니다.'
    exit 1
fi
launchctl kickstart "$domain/$label"
print 'Xonar U1 설치 완료. 로그인하면 자동으로 실행됩니다.'
print '현재 기본 출력의 볼륨·음소거, 하단 토스트와 파랑/빨강 LED를 제어합니다.'
read -r '?Enter 키를 누르면 닫습니다. '
