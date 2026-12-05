#!/usr/bin/env python3
"""Feed a Linux microphone to the analog input of an IRIS Indy."""
import argparse
import errno
import os
from pathlib import Path
import select
import shutil
import signal
import subprocess
import sys
import tempfile


def serve(emulator, fifo, capture_command):
    # HAL2 opens its input at each ADC start, then closes it on stop.
    # Open only the writer end. A dummy reader would keep the mic active.
    while emulator.poll() is None:
        try:
            fd = os.open(fifo, os.O_WRONLY | os.O_NONBLOCK)
        except OSError as exc:
            if exc.errno != errno.ENXIO:
                raise
            try:
                emulator.wait(timeout=0.05)
            except subprocess.TimeoutExpired:
                continue
            break
        with os.fdopen(fd, 'wb', buffering=0) as writer:
            os.set_blocking(fd, True)
            events = select.poll()
            events.register(fd, select.POLLERR | select.POLLHUP)
            with subprocess.Popen(capture_command, stdout=writer) as capture:
                try:
                    while emulator.poll() is None:
                        if events.poll(100):
                            break
                        if capture.poll() is not None:
                            print(f"Microphone input stopped (parec status {capture.returncode}). "
                                  "Capture will retry on the next take.", file=sys.stderr)
                            # Keep this take open until HAL2 closes the input.
                            while emulator.poll() is None and not events.poll(100):
                                pass
                            break
                finally:
                    if capture.poll() is None:
                        capture.terminate()
                        try:
                            capture.wait(timeout=2)
                        except subprocess.TimeoutExpired:
                            capture.kill()
    return emulator.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rate', required=True, choices=('44100', '48000'),
                        help='guest HAL2 input clock in Hz')
    parser.add_argument('--source', help='PulseAudio source name (default: workstation input)')
    parser.add_argument('emulator', nargs=argparse.REMAINDER,
                        help='-- followed by iris or a launcher that forwards IRIS options')
    args = parser.parse_args()
    command = args.emulator
    if command[:1] == ['--']:
        command = command[1:]
    if not command:
        parser.error('specify the IRIS command after --')
    if not shutil.which('parec'):
        parser.error('parec is required (PulseAudio or PipeWire PulseAudio service)')
    capture = ['parec', '--raw', '--format=s16le', '--channels=2',
               '--rate='+args.rate, '--latency-msec=20', '--client-name=XiriBSD Indy microphone']
    if args.source:
        capture += ['--device', args.source]
    with tempfile.TemporaryDirectory(prefix='xiri-mic-') as directory:
        fifo = Path(directory).resolve() / 'input.pcm'
        os.mkfifo(fifo, 0o600)
        # IRIS CLI devices use commas to separate options.
        if ',' in str(fifo):
            parser.error('use a temporary directory path without a comma')
        with subprocess.Popen([*command, '--device', 'audio@audio,input_file='+str(fifo)]) as emulator:
            previous = signal.signal(signal.SIGTERM, lambda *_: emulator.terminate())
            try:
                print(f"Indy microphone: {args.source or 'default input'}, {args.rate} Hz",
                      file=sys.stderr, flush=True)
                return serve(emulator, fifo, capture)
            finally:
                signal.signal(signal.SIGTERM, previous)
                if emulator.poll() is None:
                    emulator.terminate()


if __name__ == '__main__':
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
    except (OSError, RuntimeError) as exc:
        sys.exit(str(exc))
