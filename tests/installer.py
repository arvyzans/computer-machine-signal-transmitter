"""Exercise the interactive installer with an isolated shell and terminal."""
import fcntl, os, pty, select, shutil, struct, sys, tempfile, termios, time
from pathlib import Path

root = Path(sys.argv[1]).resolve()
for shell in ['/bin/zsh', '/bin/bash', shutil.which('fish')]:
    if not shell:
        continue
    with tempfile.TemporaryDirectory() as home:
        dest = Path(home) / '.local/bin/transtart'
        pid, fd = pty.fork()
        if not pid:
            os.environ.update(HOME=home, SHELL=shell, ZDOTDIR=home,
                              XDG_CONFIG_HOME=home+'/config', XDG_DATA_HOME=home+'/data',
                              XDG_CACHE_HOME=home+'/cache')
            fcntl.ioctl(1,termios.TIOCSWINSZ,struct.pack('HHHH',38 if shell=='/bin/bash' else 24,80,0,0))
            os.execl(str(root/'Install CMST.command'), 'Install CMST.command')
        def expect(keys, message):
            os.write(fd,keys)
            end = time.monotonic()+5
            output = b''
            while time.monotonic()<end:
                if not select.select([fd],[],[],0.25)[0]:
                    continue
                data=os.read(fd,65536)
                if not data:
                    break
                output+=data
                if message.encode() in output:
                    return
            raise AssertionError((shell,message,output[-400:]))
        try:
            art = '⢸⠋⣑⡦⣄' if (root/'installer/sonic.txt').exists() else 'C  M  S  T'
            expect(b'', art if shell=='/bin/bash' else 'Install CMST')
            expect(b'\r','Installed.')
            assert dest.read_bytes()==(root/'build/cmst').read_bytes()
            expect(b'2\r','Verified.')
            expect(b'3\r','Installed.')
            expect(b'5\rn','Cancelled.')
            assert dest.exists()
            expect(b'5\ry','Removed transtart.')
            assert not dest.exists()
            dest.write_text('unrelated')
            expect(b'1\r','Setup failed.')
            assert dest.read_text()=='unrelated'
            expect(b'q','\x1b[?1049l')
            print(shell,'passed')
        finally:
            os.close(fd)
            os.waitpid(pid,0)
