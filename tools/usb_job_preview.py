#!/usr/bin/env python3
import argparse
import base64
import binascii
import hashlib
import os
from pathlib import Path
import re
import signal
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import tty
import zlib

MAX_PIXELS = 65531
MAX_LINE = 512
DEVICE_ROOT = Path('/dev/serial/by-id')
STAGES = {
    'received': 'Encrypted job received', 'signature': 'Signature verified',
    'decrypted': 'Job decrypted', 'raster': 'Raster validated', 'accepted': 'Job accepted',
}


def png(width, height, pixels):
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

    stride = (width + 7) // 8
    gray = bytes(byte ^ 255 for byte in pixels)
    rows = b''.join(b'\0' + gray[i:i + stride] for i in range(0, len(gray), stride))
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 1, 0, 0, 0, 0))
            + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))


def report(message, tone=None):
    palette = {'heading': '1;36', 'step': '36', 'success': '1;32', 'error': '1;31', 'data': '2;37'}
    if tone and sys.stdout.isatty() and os.getenv('TERM') != 'dumb' and 'NO_COLOR' not in os.environ:
        message = f'\x1b[{palette[tone]}m{message}\x1b[0m'
    print(message, flush=True)


def display_inline(path, job):
    if sys.stdout.isatty():
        try:
            subprocess.run(['kitten', 'icat', '--stdin=no', '--align=left', '--transfer-mode=stream', '--detection-timeout=2', str(path)],
                           stdin=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True, timeout=6)
            return
        except (OSError, subprocess.SubprocessError):
            pass
    report(f'{job}: Inline image unavailable. PNG: {path}')


def listen(stream, folder, full_ciphertext=False):
    transfer = None
    cipher = None
    oversized = False
    while line := stream.readline(MAX_LINE + 1):
        if oversized or len(line) > MAX_LINE or not line.endswith(b'\n'):
            if transfer:
                report('Interrupted raster transfer')
            oversized = not line.endswith(b'\n')
            transfer = None
            continue
        if not line.startswith(b'TFUSB1 '):
            continue
        try:
            _, job, action, *args = line.decode('ascii').split()
            if not re.fullmatch(r'[0-9a-f]{32}', job):
                raise ValueError
            if action == 'STAGE' and len(args) == 1:
                stage = args[0]
                if cipher and cipher[0] == job:
                    _, total, seen = cipher
                    if seen != total:
                        report(f'  Ciphertext capture incomplete ({seen:,} of {total:,} bytes)', 'error')
                    cipher = None
                if stage == 'received':
                    columns = shutil.get_terminal_size().columns
                    report(f'\n── Job {job[:8]} ' + '─' * max(1, min(columns - 17, 40)), 'heading')
                report(f'  {STAGES[stage]}', 'success' if stage == 'accepted' else 'step')
            elif action == 'KEY' and len(args) == 2 and re.fullmatch(r'[0-9a-f]{32}', args[1]):
                role, key_id = args
                if role == 'signer':
                    report('  Check sender signature (ECDSA P-256)', 'step')
                    report(f'    Approved signing public key: {key_id}', 'data')
                elif role == 'recipient':
                    report('  Derive this job’s decryption key', 'step')
                    report(f'    Device key ID: {key_id}', 'data')
                    report('    ECDH P-256: device private key + job public key', 'data')
                    report('    HKDF-SHA-256: shared secret → AES-256 key', 'data')
                    report('    AES-GCM: authenticate and decrypt ciphertext', 'data')
                else:
                    raise ValueError
            elif action == 'CIPHER' and len(args) == 1 and 4 <= int(args[0]) <= 65535:
                total = int(args[0])
                cipher = (job, total, 0)
                report(f'\n  Ciphertext · {total:,} bytes', 'heading')
            elif action == 'CIPHERTEXT' and len(args) == 1 and cipher and cipher[0] == job:
                _, total, seen = cipher
                data = base64.b64decode(args[0], validate=True)
                if not 0 < len(data) <= min(144, total - seen):
                    raise ValueError
                visible = data if full_ciphertext else data[:max(0, 96 - seen)]
                encoded = base64.b64encode(visible).decode('ascii')
                columns = shutil.get_terminal_size().columns
                line_width = max(4, min(64, (columns - 5) // 4 * 4))
                for i in range(0, len(encoded), line_width):
                    report(f'    {encoded[i:i + line_width]}', 'data')
                if not full_ciphertext and seen < 96 <= seen + len(data) and total > 96:
                    report(f'    … {total - 96:,} more bytes', 'data')
                    report('    --full-ciphertext to show all', 'data')
                cipher = (job, total, seen + len(data))
            elif action == 'REJECT' and len(args) == 1 and re.fullmatch(r'[a-z0-9-]{1,50}', args[0]):
                if cipher and cipher[0] == job and cipher[2] != cipher[1]:
                    report(f'  Ciphertext capture incomplete ({cipher[2]:,} of {cipher[1]:,} bytes)', 'error')
                cipher = None
                report(f'  Job rejected ({args[0]})', 'error')
                transfer = None
            elif action == 'START' and len(args) == 4:
                width, height, count = map(int, args[:3])
                digest = args[3]
                if not (0 < width <= 65535 and 0 < height <= 65535 and
                        0 < count <= MAX_PIXELS and count == ((width + 7) // 8) * height and
                        re.fullmatch(r'[0-9a-f]{64}', digest)):
                    raise ValueError
                transfer = (job, width, height, count, digest, bytearray(), 0)
            elif transfer and transfer[0] == job:
                _, width, height, count, digest, pixels, sequence = transfer
                if action == 'DATA' and len(args) == 2 and int(args[0]) == sequence:
                    data = base64.b64decode(args[1], validate=True)
                    if not data or len(pixels) + len(data) > count:
                        raise ValueError
                    pixels.extend(data)
                    transfer = (*transfer[:-1], sequence + 1)
                elif action == 'END' and not args:
                    transfer = None
                    if len(pixels) != count or hashlib.sha256(pixels).hexdigest() != digest:
                        raise ValueError
                    path = folder / f'{job}.png'
                    path.write_bytes(png(width, height, pixels))
                    display_inline(path, job)
                else:
                    raise ValueError
            else:
                raise ValueError
        except (ValueError, KeyError, binascii.Error):
            report('Invalid or incomplete raster record')
            transfer = None
    if transfer:
        report('Interrupted raster transfer')


def main():
    parser = argparse.ArgumentParser(description='Show accepted Tinyfax jobs over USB')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--stdin', action='store_true', help='Read recorded serial lines from standard input')
    mode.add_argument('--device', help='Choose a device by its /dev/serial/by-id path')
    parser.add_argument('--full-ciphertext', action='store_true', help='Print all captured ciphertext bytes')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix='tinyfax-preview-') as tmp:
        if args.stdin:
            listen(sys.stdin.buffer, Path(tmp), args.full_ciphertext)
            return
        boards = sorted(DEVICE_ROOT.glob('usb-Espressif_USB_JTAG_serial_debug_unit_*-if00'))
        if args.device:
            device = Path(args.device)
            if device not in boards:
                parser.error('Choose a connected ESP32 by its /dev/serial/by-id path')
        elif len(boards) == 1:
            device, = boards
        else:
            parser.error('Connect an ESP32 or choose one with --device' + ''.join(f'\n  {item}' for item in boards))
        while True:
            try:
                with open(device, 'rb') as stream:
                    tty.setraw(stream.fileno())
                    report(f'Listening on {device}')
                    listen(stream, Path(tmp), args.full_ciphertext)
            except OSError as error:
                report(f'{device.name}: {error.strerror}')
            report(f'Waiting for {device.name}')
            while not device.exists():
                time.sleep(1)
            time.sleep(1)


def stop(_signal, _frame):
    raise KeyboardInterrupt


if __name__ == '__main__':
    signal.signal(signal.SIGTERM, stop)
    try:
        main()
    except KeyboardInterrupt:
        pass
