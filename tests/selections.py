"""Run on a private X display from the SDK root."""
import subprocess as sp
import time
import tempfile


def read(selection, target='UTF8_STRING'):
    return sp.check_output(['xclip', '-selection', selection, '-target', target, '-o'],
                           text=True, timeout=4)


with tempfile.TemporaryDirectory() as folder:
    image = folder + '/selections.zx'
    sp.run(['./ziran', 'build', 'modules/clipboard/tests/selections.tsx', '--target', 'zx', '-o', image], check=True)
    app = sp.Popen(['build/ziran-run', image])
    try:
        sp.check_output(['xdotool', 'search', '--sync', '--name', '^Selection owner$'], timeout=45)
        time.sleep(.3)
        assert read('primary') == 'first'
        assert 'text/html' not in read('primary', 'TARGETS')
        assert 'text/html' in read('clipboard', 'TARGETS')
        assert read('clipboard') == 'λ' * 40000
        assert read('clipboard', 'text/html') == '<pre>' + 'λ' * 40000 + '</pre>'
        with sp.Popen(['xclip', '-selection', 'primary', '-quiet'], stdin=sp.PIPE) as other:
            try:
                other.stdin.write(b'external')
                other.stdin.close()
                for _ in range(40):
                    time.sleep(.05)
                    if read('clipboard') == 'plain':
                        break
                assert read('clipboard') == 'plain'
                assert 'text/html' not in read('clipboard', 'TARGETS')
                assert read('primary') == 'external'
            finally:
                other.terminate()
                other.wait(timeout=3)
        print('Independent PRIMARY, HTML and UTF-8 INCR transfers, owner change and plain replacement passed')
    finally:
        app.terminate()
        app.wait(timeout=4)
