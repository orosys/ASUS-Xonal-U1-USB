#!/usr/bin/env python3
"""Temporarily pause the dial agent so real input cannot race this live test."""
import os
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parent.parent
job = f'gui/{os.getuid()}/local.xonar-u1.controls'
paused = subprocess.run(['launchctl', 'kill', 'SIGSTOP', job], capture_output=True).returncode == 0
try:
    result = subprocess.run([str(root / 'build' / 'test-routing')])
finally:
    if paused:
        subprocess.run(['launchctl', 'kill', 'SIGCONT', job], check=True)
sys.exit(result.returncode)
