"""CELSYNIQ CLASSIC 1.2.0. Wgrywanie dla ESP32-S3 N16R8."""
from pathlib import Path
import argparse
import hashlib
import subprocess
import sys

folder = Path(__file__).resolve().parent
parts = [('0x0', 'bootloader.bin'), ('0x8000', 'partitions.bin'), ('0x10000', 'CELSYNIQ_CLASSIC_1.2.0.bin')]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('port', help='np. COM5 lub /dev/ttyACM0')
parser.add_argument('--check', action='store_true', help='tylko sprawdź pliki')
args = parser.parse_args()
checksums = {s[1]: s[0] for line in (folder / 'SHA256SUMS.txt').read_text(encoding='utf8').splitlines() if (s := line.split(maxsplit=1))}
cmd = [sys.executable, '-m', 'esptool', '--chip', 'esp32s3', '--port', args.port, '--baud', '460800', 'write-flash']
for address, name in parts:
    rel = 'firmware/' + name
    f = folder / rel
    if hashlib.sha256(f.read_bytes()).hexdigest() != checksums[rel]:
        sys.exit('Niezgodna suma pliku ' + name)
    cmd.extend([address, str(f)])
print('Sprawdzono komplet firmware dla ESP32-S3 N16R8.')
if not args.check:
    print('GPIO16 steruje przekaźnikiem. Wgrywanie na port', args.port, flush=True)
    subprocess.run(cmd, check=True)
