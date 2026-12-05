"""Check the launcher's on-demand capture without accessing a microphone."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import textwrap
import unittest


LAUNCHER = Path(__file__).resolve().parents[1] / 'scripts/run-iris-microphone.py'


class IrisMicrophoneTest(unittest.TestCase):
    def test_guest_opens_the_microphone_twice_then_exits(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            capture = work / 'parec'
            capture.write_text(f'#!{sys.executable}\n' + textwrap.dedent("""\
                import os, signal, sys, time
                from pathlib import Path

                log = Path(os.environ['TEST_CAPTURE_LOG'])
                assert sys.argv[sys.argv.index('--device') + 1] == 'test-source'
                assert '--rate=44100' in sys.argv
                def stopped(*_):
                    with log.open('a') as f:
                        f.write('stop\\n')
                    sys.exit(0)
                signal.signal(signal.SIGTERM, stopped)
                with log.open('a') as f:
                    f.write('start\\n')
                os.write(1, b'pcm')
                while True:
                    time.sleep(1)
                """))
            capture.chmod(0o755)
            emulator = work / 'guest.py'
            emulator.write_text(textwrap.dedent("""\
                import os, sys, time
                from pathlib import Path

                assert sys.argv[-2] == '--device'
                prefix = 'audio@audio,input_file='
                assert sys.argv[-1].startswith(prefix)
                fifo = Path(sys.argv[-1][len(prefix):])
                Path('fifo-path').write_text(str(fifo))
                log = Path(os.environ['TEST_CAPTURE_LOG'])
                time.sleep(.15)
                assert not log.exists()
                for take in (1, 2):
                    with fifo.open('rb', buffering=0) as mic:
                        assert mic.read(3) == b'pcm'
                    for _ in range(100):
                        if log.read_text().splitlines().count('stop') == take:
                            break
                        time.sleep(.025)
                    else:
                        raise AssertionError('capture still active after guest closed input')
                sys.exit(7)
                """))
            log = work / 'takes'
            env = dict(os.environ, PATH=directory + os.pathsep + os.environ['PATH'],
                       TEST_CAPTURE_LOG=str(log))
            result = subprocess.run(
                [sys.executable, LAUNCHER, '--rate', '44100', '--source', 'test-source',
                 '--', sys.executable, emulator], env=env, cwd=work,
                timeout=12, capture_output=True, text=True)
            self.assertEqual(result.returncode, 7, result.stderr)
            self.assertEqual(log.read_text().splitlines(), ['start', 'stop'] * 2)
            self.assertFalse(Path((work / 'fifo-path').read_text()).exists())
