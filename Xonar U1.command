#!/bin/zsh
set -euo pipefail
cd -- "${0:A:h}"
if [[ ! -x build/xonar || Sources/xonar.m -nt build/xonar ]]; then
    make
fi
./build/xonar use-output
./build/xonar volume 25
./build/xonar mute off
python3 scripts/controls-service.py install
print '\nXonar U1이 기본 출력이며 볼륨은 25%입니다.'
print '본체 다이얼로 음량 조절, 짧게 클릭하면 음소거가 전환됩니다.'
read -r '?Enter 키를 누르면 닫습니다. '
