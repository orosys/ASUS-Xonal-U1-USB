#!/bin/zsh
# Optional, independent of the dial service.
set -euo pipefail
cd -- "${0:A:h}"
label='local.xonar-u1.mic'
domain="gui/$(id -u)"
support="$HOME/Library/Application Support/Xonar U1"
plist="$HOME/Library/LaunchAgents/$label.plist"
driver="/Library/Audio/Plug-Ins/HAL/XonarU1Mic.driver"
if [[ ! -x ./xonar || ! -d ./XonarU1Mic.driver ]]; then
    print -u2 '압축을 푼 설치 폴더에서 실행하세요.'
    exit 1
fi
if ! cmp -s ./XonarU1Mic.driver/Contents/MacOS/XonarU1Mic "$driver/Contents/MacOS/XonarU1Mic" || ! cmp -s ./XonarU1Mic.driver/Contents/Info.plist "$driver/Contents/Info.plist"; then
    print 'Xonar U1 Mic를 모든 사용자용 오디오 입력으로 등록합니다. 관리자 인증이 필요합니다.'
    ./MicDriver.command install
fi
if ! ./xonar mic-status; then
    print '보정 장치를 불러오려면 macOS 오디오 서비스 재시작이 필요합니다. 통화와 재생이 잠시 중단됩니다.'
    read -r 'reply?지금 진행하려면 y를 입력하세요. 나중에 하려면 재부팅 후 이 파일을 다시 실행하세요. '
    [[ "$reply" == y || "$reply" == Y ]] || exit 0
    /usr/bin/osascript -e 'do shell script "/usr/bin/killall -TERM coreaudiod" with administrator privileges'
    for attempt in {1..40}; do
        if ./xonar mic-status >/dev/null 2>&1; then break; fi
        sleep 0.25
    done
    ./xonar mic-status
fi
./xonar input-status
mkdir -p -- "$support" "$HOME/Library/LaunchAgents" "$HOME/Library/Caches"
bundle="$support/Xonar U1 Mic.app"
executable="$bundle/Contents/MacOS/xonar"
launchctl bootout "$domain/$label" >/dev/null 2>&1 || true
mkdir -p -- "$bundle/Contents/MacOS"
cp -- XonarInfo.plist "$bundle/Contents/Info.plist"
plutil -replace CFBundleIdentifier -string "$label" "$bundle/Contents/Info.plist"
plutil -replace CFBundleName -string 'Xonar U1 Mic' "$bundle/Contents/Info.plist"
cp -- xonar "$executable.new"
chmod 755 "$executable.new"
mv -f -- "$executable.new" "$executable"
codesign --force --sign - --identifier "$label" "$bundle"
temporary_plist=$(mktemp)
trap 'rm -f -- "$temporary_plist"' EXIT
plutil -create xml1 "$temporary_plist"
plutil -insert Label -string "$label" "$temporary_plist"
plutil -insert ProgramArguments -xml '<array/>' "$temporary_plist"
plutil -insert ProgramArguments.0 -string "$executable" "$temporary_plist"
plutil -insert ProgramArguments.1 -string mic-service "$temporary_plist"
plutil -insert RunAtLoad -bool YES "$temporary_plist"
plutil -insert KeepAlive -bool YES "$temporary_plist"
plutil -insert ThrottleInterval -integer 10 "$temporary_plist"
plutil -insert ProcessType -string Interactive "$temporary_plist"
plutil -insert StandardOutPath -string /dev/null "$temporary_plist"
plutil -insert StandardErrorPath -string "$support/mic.log" "$temporary_plist"
cp -- "$temporary_plist" "$plist"
for attempt in {1..20}; do
    if launchctl bootstrap "$domain" "$plist" >/dev/null 2>&1; then break; fi
    sleep 0.25
done
launchctl print "$domain/$label" >/dev/null
print '마이크 권한 창이 뜨면 Xonar U1 Mic를 허용하세요.'
print '보정 기준은 U1의 Microphone 입력 48kHz, 입력 음량 100%입니다. 출력 설정과 마이크 음소거 상태는 그대로 둡니다.'
if [[ -t 0 ]] && read -r 'reply?U1의 마이크 소스와 입력 음량을 이 기준에 맞추고 Xonar U1 Mic를 기본 입력으로 선택할까요? [y/N] ' && [[ "$reply" == [yY] ]]; then
    ./xonar input-source mic
    ./xonar input-volume 100
    ./xonar use-mic
else
    print '시스템 설정 → 사운드 → 입력에서 USB Advanced Audio Device의 Microphone을 설정한 뒤 Xonar U1 Mic를 선택하세요.'
fi
print '필요하면 오디오 MIDI 설정에서 U1의 입력 포맷을 48,000Hz로 지정하세요.'
