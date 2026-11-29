import base64
import hashlib
import os
import pty
import select
import time
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

CLI = Path(__file__).with_name('usb_job_preview.py')


class PreviewTest(unittest.TestCase):
    def test_setup_raster_is_not_a_job(self):
        job = '05' * 16
        pixels = b'\xaa'
        digest = hashlib.sha256(pixels).hexdigest()
        def raster(kind):
            return f'TFUSB1 {job} {kind} 8 1 1 {digest}\nTFUSB1 {job} DATA 0 qg==\nTFUSB1 {job} END\n'
        stream = f'TFUSB1 {job} HOTSPOT VGlueWZheA== c2V0dXBwYXNz\n' + raster('SETUP') + raster('SETUP_URL')
        result = subprocess.run([sys.executable, str(CLI), '--stdin'], input=stream, text=True,
                                capture_output=True, check=True, timeout=5)
        self.assertIn('Wi-Fi setup', result.stdout)
        self.assertIn('SSID: Tinyfax', result.stdout)
        self.assertIn('Password: setuppass', result.stdout)
        self.assertIn('http://192.168.4.1/', result.stdout)
        self.assertEqual(result.stdout.count('PNG:'), 2)
        self.assertNotIn('Job accepted', result.stdout)

    def test_ciphertext_preview_and_full_output(self):
        job = '03' * 16
        data = bytes(range(120))
        stream = f'TFUSB1 {job} STAGE received\nTFUSB1 {job} CIPHER 120\n'
        stream += f'TFUSB1 {job} CIPHERTEXT {base64.b64encode(data).decode()}\nTFUSB1 {job} STAGE signature\n'
        for flags, expected in [([], data[:96]), (['--full-ciphertext'], data)]:
            result = subprocess.run([sys.executable, str(CLI), '--stdin', *flags], input=stream,
                                    text=True, capture_output=True, check=True, timeout=5)
            lines = [line.strip() for line in result.stdout.splitlines() if line.startswith('    ') and '…' not in line and '--' not in line]
            self.assertEqual(base64.b64decode(''.join(lines)), expected)
            self.assertNotIn('\x1b', result.stdout)
            self.assertLess(result.stdout.index('Ciphertext'), result.stdout.index('Signature verified'))

    def test_reconnect_follows_selected_identity(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            selected = root / 'usb-Espressif_USB_JTAG_serial_debug_unit_selected-if00'
            other = root / 'usb-Espressif_USB_JTAG_serial_debug_unit_other-if00'
            fds = []

            def attach(path):
                master, slave = pty.openpty()
                fds.extend([master, slave])
                path.symlink_to(os.ttyname(slave))
                return master, slave

            master, slave = attach(selected)
            attach(other)
            code = ('import runpy,sys; from pathlib import Path; '
                    'm=runpy.run_path(sys.argv.pop(1)); '
                    'm["main"].__globals__["DEVICE_ROOT"]=Path(sys.argv.pop(1)); m["main"]()')
            process = subprocess.Popen([sys.executable, '-u', '-c', code, str(CLI), tmp, '--device', str(selected)],
                                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, bufsize=0)
            output = b''

            def expect(text):
                nonlocal output
                deadline = time.monotonic() + 5
                while text not in output and time.monotonic() < deadline:
                    if select.select([process.stdout], [], [], 0.2)[0]:
                        output += os.read(process.stdout.fileno(), 4096)
                self.assertIn(text, output)
                output = b''

            try:
                expect(b'Listening on')
                partial = f'TFUSB1 {"02" * 16} START 8 1 1 {"00" * 32}\n'.encode()
                os.write(master, partial)
                os.write(master, f'TFUSB1 {"02" * 16} STAGE accepted\n'.encode())
                expect(b'Job accepted')
                selected.unlink()
                for fd in (master, slave):
                    os.close(fd)
                    fds.remove(fd)
                expect(b'Waiting for usb-Espressif_USB_JTAG_serial_debug_unit_selected-if00')
                new_master, _ = attach(selected)
                expect(b'Listening on')
                os.write(new_master, f'TFUSB1 {"02" * 16} END\n'.encode())
                expect(b'Invalid or incomplete raster record')
            finally:
                process.terminate()
                process.wait(timeout=3)
                process.stdout.close()
                for fd in fds:
                    os.close(fd)

    def test_only_complete_verified_raster_launches_viewer(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            viewer = root / 'kitten'
            viewer.write_text('#!/bin/sh\n[ "$1" = icat ] || exit 2\nfor arg do image=$arg; done\nprintf "%s\\n" "$image" >> "$CALLS"\ncp "$image" "$COPY"\nexit 1\n')
            viewer.chmod(0o700)
            pixels = b'\xaa'
            digest = hashlib.sha256(pixels).hexdigest()
            job = '01' * 16
            prefix = f'TFUSB1 {job}'
            good = f'{prefix} START 8 1 1 {digest}'
            data = base64.b64encode(pixels).decode()
            stream = '\n'.join(['console noise', f'{prefix} STAGE received', f'{prefix} REJECT signature',
                                good, f'{prefix} END', good,
                                f'{prefix} DATA 0 AA==', f'{prefix} END', good,
                                f'{prefix} DATA 0 {data}', f'{prefix} END', good, ''])
            master, slave = pty.openpty()
            try:
                subprocess.run([sys.executable, str(CLI), '--stdin'], input=stream,
                               text=True, stdout=slave, stderr=subprocess.PIPE, check=True, timeout=5,
                               env={**os.environ, 'PATH': f'{root}:{os.environ["PATH"]}',
                                    'CALLS': str(root / 'calls'), 'COPY': str(root / 'copy')})
                output = os.read(master, 4096).decode()
            finally:
                os.close(master)
                os.close(slave)
            calls = (root / 'calls').read_text().splitlines()
            self.assertEqual(len(calls), 1)
            self.assertFalse(Path(calls[0]).exists())
            self.assertIn('Inline image unavailable', output)
            self.assertIn('Encrypted job received', output)
            self.assertIn('Job rejected (signature)', output)
            self.assertNotIn('Signature verified', output)
            self.assertNotIn('console noise', output)
            import struct
            import zlib
            png = (root / 'copy').read_bytes()
            self.assertEqual(png[:8], b'\x89PNG\r\n\x1a\n')
            self.assertEqual(struct.unpack('>IIBB', png[16:26]), (8, 1, 1, 0))
            length = int.from_bytes(png[33:37], 'big')
            self.assertEqual(zlib.decompress(png[41:41 + length]), b'\x00\x55')
