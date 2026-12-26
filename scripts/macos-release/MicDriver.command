#!/bin/zsh
# SPDX-License-Identifier: GPL-3.0-or-later
# Copy only the verified HAL bundle's three files. No user-writable shell
# script is executed by the privileged shell.
set -euo pipefail
cd -- "${0:A:h}"
case "${1:-}" in
  install)
    bundle="$PWD/XonarU1Mic.driver"
    /usr/bin/codesign --verify --strict "$bundle"
    [[ "$(/usr/bin/plutil -extract CFBundleIdentifier raw "$bundle/Contents/Info.plist")" == local.xonar-u1.mic.driver ]]
    # The administrator process cannot read protected user Documents folders.
    stage=$(/usr/bin/mktemp -d /private/tmp/xonar-mic.XXXXXXXX)
    trap '/bin/rm -rf -- "$stage"' EXIT
    /usr/bin/ditto --noextattr --norsrc "$bundle" "$stage/XonarU1Mic.driver"
    /usr/bin/codesign --verify --strict "$stage/XonarU1Mic.driver"
    /usr/bin/osascript - "$stage/XonarU1Mic.driver" <<'APPLESCRIPT'
on run argv
    set src to quoted form of (item 1 of argv) & "/Contents"
    set dest to "/Library/Audio/Plug-Ins/HAL/XonarU1Mic.driver"
    set cmd to "set -eu; dst=" & dest & "; cd /Library/Audio/Plug-Ins/HAL; if test -e \"$dst\"; then test ! -L \"$dst\" && test \"$(/usr/bin/plutil -extract CFBundleIdentifier raw \"$dst/Contents/Info.plist\")\" = local.xonar-u1.mic.driver || exit 2; fi; tmp=$(/usr/bin/mktemp -d .U1.XXXXXXXX); trap '/bin/rm -rf -- \"$tmp\"' EXIT; x=$tmp/XonarU1Mic.driver; /bin/mkdir -p $x/Contents/MacOS $x/Contents/_CodeSignature; /usr/bin/install -m 644 " & src & "/Info.plist $x/Contents; /usr/bin/install -m 644 " & src & "/_CodeSignature/CodeResources $x/Contents/_CodeSignature; /usr/bin/install -m 755 " & src & "/MacOS/XonarU1Mic $x/Contents/MacOS; /usr/bin/codesign --verify --strict $x; test \"$(/usr/bin/plutil -extract CFBundleIdentifier raw $x/Contents/Info.plist)\" = local.xonar-u1.mic.driver; if test -e \"$dst\"; then /bin/mv \"$dst\" $tmp/old; fi; /bin/mv $x \"$dst\" || { if test -d $tmp/old; then /bin/mv $tmp/old \"$dst\"; fi; exit 1; }"
    do shell script cmd with administrator privileges
end run
APPLESCRIPT
    ;;
  remove)
    /usr/bin/osascript <<'APPLESCRIPT'
do shell script "set -eu; dst=/Library/Audio/Plug-Ins/HAL/XonarU1Mic.driver; test -e \"$dst\" || exit 0; test ! -L \"$dst\"; test \"$(/usr/bin/plutil -extract CFBundleIdentifier raw \"$dst/Contents/Info.plist\")\" = local.xonar-u1.mic.driver; /bin/rm -rf -- \"$dst\"" with administrator privileges
APPLESCRIPT
    ;;
  *) print -u2 'Usage: MicDriver.command install|remove'; exit 2 ;;
esac
