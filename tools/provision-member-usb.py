import argparse
import json
import sys
import time

import serial


def main():
    parser = argparse.ArgumentParser(description='Provision a Tinyfax member over its boot USB console')
    parser.add_argument('port', help='ESP32 USB serial device')
    args = parser.parse_args()
    profile = json.load(sys.stdin)
    fields = ('member', 'root', 'device', 'browser', 'hotspot_password', 'sender_url')
    payload = (json.dumps({key: profile[key] for key in fields}) + '\n').encode()
    port = serial.Serial(baudrate=115200, timeout=.2, write_timeout=2)
    port.dtr = True
    port.rts = False
    port.port = args.port
    with port:
        port.write(b'~\n')
        time.sleep(.8)
        started = time.monotonic()
        last_sent = 0
        while time.monotonic() - started < 12:
            line = port.readline()
            if b'Stack canary' in line or b'Guru Meditation' in line:
                raise SystemExit(line.decode(errors='replace').strip())
            if b'USB provisioning ready' in line:
                print('USB provisioning ready')
            if b'Member identity saved' in line:
                print('Member identity saved')
                return
            if b'Member identity rejected' in line:
                raise SystemExit('Device rejected the member configuration')
            if time.monotonic() - last_sent > 1:
                port.write(b'\n')
                for offset in range(0, len(payload), 32):
                    port.write(payload[offset:offset + 32])
                    port.flush()
                    time.sleep(.035)
                last_sent = time.monotonic()
        raise SystemExit('Provisioning did not respond. Reboot the chosen ESP32 into its boot console and retry.')


if __name__ == '__main__':
    main()
