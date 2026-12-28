"""Generate local-only sources and build the PS Vita app from a personal EX3 copy."""
import argparse
from pathlib import Path
import os
import subprocess
import sys
import zlib

root = Path(__file__).resolve().parent
source = root / 'source'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('exe', type=Path, help='Path to RBO_Ex3.exe (English v9)')
parser.add_argument('--upstream',type=Path,help='Existing checkout at the pinned upstream commit')
parser.add_argument('--prepare-only',action='store_true',help='Generate core/ and native/ without invoking VitaSDK')
args = parser.parse_args()
exe = args.exe.resolve()
if not exe.is_file() or exe.stat().st_size != 671948 or zlib.crc32(exe.read_bytes()) != 0x3dbfcc81:
    parser.error('Expected your English v9 RBO_Ex3.exe (671948 bytes, CRC32 3DBFCC81).')
if args.upstream and not args.upstream.is_dir():
    parser.error('Provide an existing checkout or omit --upstream to download the required sources.')
env = dict(os.environ, PYTHONUTF8='1')
def run(*cmd):
    subprocess.run(cmd, cwd=source, env=env, check=True)
run(sys.executable, 'prepare.py', *([str(args.upstream.resolve())] if args.upstream else []))
run(sys.executable, 'translate.py', str(exe))
if not args.prepare_only:
    if os.name == 'nt':
        run(sys.executable, str(root / 'build-windows.py'))
    else:
        run('bash', str(root / 'build.sh'))
    print('VPK written to',source / 'RBO-Vita.vpk')

