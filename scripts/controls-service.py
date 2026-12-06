#!/usr/bin/env python3
"""Install/remove the current user's Xonar dial LaunchAgent. No sudo needed."""
import os
from pathlib import Path
import plistlib
import shutil
import subprocess
import sys
import time

root = Path(__file__).resolve().parent.parent
label = 'local.xonar-u1.controls'
domain = f'gui/{os.getuid()}'
support = Path.home() / 'Library' / 'Application Support' / 'Xonar U1'
plist = Path.home() / 'Library' / 'LaunchAgents' / f'{label}.plist'

def run(*args, check=True):
    return subprocess.run(args, check=check)

if len(sys.argv) != 2 or sys.argv[1] not in ('install', 'uninstall', 'status'):
    sys.exit('Usage: controls-service.py install|uninstall|status')
if sys.argv[1] == 'status':
    sys.exit(run('launchctl', 'print', f'{domain}/{label}', check=False).returncode)
if sys.argv[1] == 'uninstall':
    run('launchctl', 'bootout', f'{domain}/{label}', check=False)
    plist.unlink(missing_ok=True)
    (support / 'xonar').unlink(missing_ok=True)
    shutil.rmtree(support / 'Xonar U1 Controls.app', ignore_errors=True)
    print('Xonar dial service removed. Playback and software volume remain available.')
    sys.exit(0)

run('make', '-C', str(root))
support.mkdir(parents=True, exist_ok=True)
plist.parent.mkdir(parents=True, exist_ok=True)
run('launchctl', 'bootout', f'{domain}/{label}', check=False)
bundle = support / 'Xonar U1 Controls.app'
executable = bundle / 'Contents' / 'MacOS' / 'xonar'
executable.parent.mkdir(parents=True, exist_ok=True)
shutil.copy2(root / 'Sources' / 'Info.plist', bundle / 'Contents' / 'Info.plist')
temporary = executable.with_suffix('.new')
shutil.copy2(root / 'build' / 'xonar', temporary)
temporary.chmod(0o755)
temporary.replace(executable)
run('codesign', '--force', '--sign', '-', '--identifier', label, str(bundle))
# Retain the previous command-line path for existing shortcuts.
(support / 'xonar').unlink(missing_ok=True)
(support / 'xonar').symlink_to(executable)
config = {
    'Label': label,
    'ProgramArguments': [str(executable), 'controls'],
    'RunAtLoad': True,
    'KeepAlive': True,
    'ThrottleInterval': 10,
    'ProcessType': 'Interactive',
    'StandardOutPath': '/dev/null',
    'StandardErrorPath': str(support / 'controls.log'),
}
with plist.open('wb') as stream:
    plistlib.dump(config, stream)
for attempt in range(20):
    result = subprocess.run(['launchctl', 'bootstrap', domain, str(plist)], capture_output=True, text=True)
    if result.returncode == 0:
        break
    time.sleep(0.25)  # launchd may still be releasing the previous job after bootout
else:
    sys.exit(result.stderr)
run('launchctl', 'kickstart', f'{domain}/{label}')
print('Xonar dial service installed. It restarts after login or device reconnection.')
