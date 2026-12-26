#!/usr/bin/env python3
"""Package prebuilt macOS Universal and Windows x64/ARM64 binaries at repo root."""
from pathlib import Path
import argparse
import hashlib
import plistlib
import zipfile

root = Path(__file__).resolve().parent.parent
parser = argparse.ArgumentParser()
parser.add_argument('--platform', choices=('all', 'mac', 'windows'), default='all')
parser.add_argument('--output-dir', type=Path, default=root)
args = parser.parse_args()
args.output_dir.mkdir(parents=True, exist_ok=True)
notices = ('THIRD_PARTY_NOTICES.md', 'RELEASE_NOTES.md', 'SECURITY.md')

def add(archive, source, name, executable=False):
    source = Path(source)
    info = zipfile.ZipInfo(name)
    info.create_system = 3
    info.external_attr = (0o100755 if executable else 0o100644) << 16
    info.compress_type = zipfile.ZIP_DEFLATED
    data = source.read_bytes()
    if source.suffix == '.cmd':
        data = data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
    archive.writestr(info, data)

def add_notices(archive, prefix, version=None):
    if version is None:
        add(archive, root / 'VERSION', prefix + 'VERSION')
    else:
        archive.writestr(zipfile.ZipInfo(prefix + 'VERSION'), version + '\n')
    for name in notices:
        add(archive, root / name, prefix + name)
    for source in sorted((root / 'third_party').rglob('*')):
        if source.is_file():
            add(archive, source, prefix + source.relative_to(root).as_posix())

mac = args.output_dir / 'XonarU1-macOS.zip'
if args.platform in ('all', 'mac'):
    mac_version = plistlib.loads((root / 'Sources/Info.plist').read_bytes())['CFBundleShortVersionString']
    with zipfile.ZipFile(mac, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        prefix = 'XonarU1-macOS/'
        add(archive, root / 'build/xonar-universal', prefix + 'xonar', True)
        add(archive, root / 'Sources/Info.plist', prefix + 'XonarInfo.plist')
        for name in ('Install.command', 'Uninstall.command', 'README-Mac.txt',
                     'Install-Mic.command', 'Uninstall-Mic.command', 'MicDriver.command'):
            add(archive, root / 'scripts/macos-release' / name, prefix + name, name.endswith('.command'))
        bundle = 'XonarU1Mic.driver/Contents/'
        for name in ('Info.plist', 'MacOS/XonarU1Mic', '_CodeSignature/CodeResources'):
            add(archive, root / 'build' / bundle / name, prefix + bundle + name, name.startswith('MacOS/'))
        add(archive, root / 'LICENSE', prefix + 'LICENSE')
        add_notices(archive, prefix, mac_version)
        add_notices(archive, prefix + 'Source/', mac_version)
        for name in ('docs/jack-detection-investigation.md', 'docs/microphone-investigation.md'):
            add(archive, root / name, prefix + 'Source/' + name)
        for name in ('LICENSE', 'Makefile', 'README.md', '.gitignore'):
            add(archive, root / name, prefix + 'Source/' + name)
        for folder in ('Sources', 'tests', 'scripts'):
            for source in sorted((root / folder).rglob('*')):
                if source.is_file() and source.suffix in ('.m', '.h', '.c', '.py', '.command', '.txt', '.plist'):
                    add(archive, source, prefix + 'Source/' + source.relative_to(root).as_posix(), source.suffix == '.command')

win = args.output_dir / 'XonarU1-Windows11.zip'
if args.platform in ('all', 'windows'):
    with zipfile.ZipFile(win, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        hashes = []
        for arch in ('x64', 'arm64'):
            binary = root / 'windows/dist' / f'XonarU1Controls-{arch}.exe'
            add(archive, binary, binary.name)
            hashes.append(f'{hashlib.sha256(binary.read_bytes()).hexdigest()}  {binary.name}\n')
        archive.writestr('SHA256SUMS.txt', ''.join(hashes))
        add(archive, root / 'LICENSE', 'LICENSE')
        add_notices(archive, '')
        add_notices(archive, 'Source/')
        add(archive, root / 'windows/README-Windows.md', 'README-Windows.md')
        for name in ('install.ps1', 'uninstall.ps1', 'install.cmd', 'uninstall.cmd'):
            add(archive, root / 'windows/scripts' / name, name)
        for folder in ('src', 'scripts', 'tests'):
            for source in sorted((root / 'windows' / folder).rglob('*')):
                if source.is_file():
                    add(archive, source, 'Source/windows/' + source.relative_to(root / 'windows').as_posix())
        for name in ('CMakeLists.txt', 'README-Windows.md'):
            add(archive, root / 'windows' / name, 'Source/windows/' + name)
        add(archive, root / 'Sources/dial.h', 'Source/Sources/dial.h')
        add(archive, root / 'LICENSE', 'Source/LICENSE')

checksums = []
# A platform-only build also preserves the other archive in the checksum list.
for package in (mac, win):
    if not package.is_file():
        continue
    with zipfile.ZipFile(package) as archive:
        assert archive.testzip() is None
        assert len(archive.namelist()) == len(set(archive.namelist()))
    checksums.append(f'{hashlib.sha256(package.read_bytes()).hexdigest()}  {package.name}\n')
    print(f'{package.name}: {package.stat().st_size:,} bytes, verified')
(args.output_dir / 'SHA256SUMS.txt').write_text(''.join(checksums))
