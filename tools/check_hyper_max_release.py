#!/usr/bin/env python3
"""Validate HYPER MAX as a Windows update over a stock Test 30 installation."""
import argparse
from hashlib import file_digest
import os
from pathlib import Path
import shutil
import struct
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile

DATA = 'data/hyper-max/'
PROGRAM_SHA256 = b'fdfbc649449808864e1fa3f9d4192691a2510c5f35490b9873b3559bc1fd828c'
REQUIRED = {
    'AlphaAnthology.exe': None,
    'data/menu/hyper-max-logo.rgba': None,
    DATA+'max-title-badge.rgba': 8 + 156*39*4,
    DATA+'program.bin': 0x400000,
    DATA+'program_extra.bin': 0xaf0000,
    DATA+'graphics.bin': 0x6000000,
    DATA+'tables/carte.txt': None,
    'Setup_HYPER_MAX.cmd': None,
    'verification/hyper_max_versus.input': None,
}

def validate_archive(archive):
    names = archive.namelist()
    if len(set(names)) != len(names):
        raise ValueError('Duplicate release paths')
    missing = sorted(REQUIRED.keys() - set(names))
    if missing:
        raise ValueError('Missing required release files: ' + ', '.join(missing))
    for name, expected in REQUIRED.items():
        size = archive.getinfo(name).file_size
        if not size or expected is not None and size != expected:
            raise ValueError(f'Invalid release file size for {name}')
    if not any(n.startswith(DATA+'tables/') and n.endswith('.bin') for n in names):
        raise ValueError('The HYPER MAX bank tables are missing')
    with archive.open(DATA+'program.bin') as program:
        fingerprint = file_digest(program,'sha256').hexdigest().encode('ascii')
    if fingerprint != PROGRAM_SHA256:
        raise ValueError('The release contains a different game program under the HYPER MAX path')
    launcher = archive.read('AlphaAnthology.exe')
    if launcher[:2] != b'MZ' or len(launcher) < 64:
        raise ValueError('AlphaAnthology.exe is not a Windows executable')
    pe_offset = struct.unpack_from('<I',launcher,60)[0]
    if launcher[pe_offset:pe_offset+6] != b'PE\x00\x00d\x86':
        raise ValueError('AlphaAnthology.exe is not Windows x64')
    if fingerprint not in launcher or b'This executable does not include the compiled HYPER MAX program' in launcher:
        raise ValueError('The launcher was built for different HYPER MAX game data')
    with archive.open('data/menu/hyper-max-logo.rgba') as icon:
        magic, width, height = struct.unpack('<8sII', icon.read(16))
        size = archive.getinfo(icon.name).file_size
        if magic != b'AAMENU1\0' or not width or not height or size != 16 + width*height*4:
            raise ValueError('Invalid HYPER MAX carousel artwork')
    with archive.open(DATA+'max-title-badge.rgba') as badge:
        if struct.unpack('<II',badge.read(8)) != (156,39):
            raise ValueError('Invalid HYPER MAX title badge')
    invalid = archive.testzip()
    if invalid:
        raise ValueError(f'Damaged archive entry {invalid}')

def validate_windows_install(archive,base):
    if os.name != 'nt':
        raise ValueError('The extracted Windows installation check requires Windows')
    if (base/DATA).exists():
        raise ValueError('Use the stock Test 30 installation for the clean upgrade check')
    with TemporaryDirectory(prefix='anthology-hyper-max-') as tmp:
        installed=Path(tmp)/'game'
        shutil.copytree(base,installed)
        archive.extractall(installed)
        setup=subprocess.run(['cmd.exe','/d','/c','Setup_HYPER_MAX.cmd','--prepare-only'],
                             cwd=installed, capture_output=True, text=True, stdin=subprocess.DEVNULL, timeout=120)
        if setup.returncode:
            raise ValueError('The extracted update could not provision its HYPER audio: '+setup.stdout+setup.stderr)
        capture=Path(tmp)/'HYPER_MAX_Versus.bmp'
        inputs=installed/'verification/hyper_max_versus.input'
        run=subprocess.run([str(installed/'AlphaAnthology.exe'),'--check-hyper-max-launch',
                            '--script',str(inputs),'--frames','1100','--capture',str(capture),'--wide'],
                           cwd=installed,capture_output=True,text=True,timeout=120)
        if (run.returncode or 'HYPER MAX native card and isolated save paths passed' not in run.stdout or
            'Frontend capture 1100 ticks' not in run.stdout or not capture.is_file() or
            capture.read_bytes()[:2]!=b'BM'):
            raise ValueError('The extracted Windows build failed its HYPER MAX launch and replay: '+run.stdout+run.stderr)
        print('Extracted Windows install ran the HYPER MAX card and 1,100 replay ticks.')
        print('The recorded replay reached the capture point with a valid game image.')


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive',type=Path)
    parser.add_argument('--windows-test30',type=Path)
    options=parser.parse_args()
    with ZipFile(options.archive) as package:
        validate_archive(package)
        print('Archive contains the HYPER MAX program, extension, graphics, bank tables and both images.')
        if options.windows_test30:
            validate_windows_install(package,options.windows_test30)
        else:
            print('Windows extracted-install playtesting is pending.')

if __name__=='__main__':
    try:
        main()
    except (ValueError,OSError,subprocess.SubprocessError) as error:
        raise SystemExit(str(error))
