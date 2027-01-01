"""Run the registered command in separate working directories and clean shell sessions."""
from pathlib import Path
import fcntl
import os
import pty
import select
import shutil
import struct
import subprocess
import sys
import tempfile
import termios
import time

root = Path(sys.argv[1]).resolve()
app = Path(sys.argv[2]).resolve() if len(sys.argv)>2 else root/'build/cmst'
binary = app.read_bytes()

def run(shell, env, directory, steps):
    pid, fd = pty.fork()
    if not pid:
        os.chdir(directory)
        fcntl.ioctl(1, termios.TIOCSWINSZ, struct.pack('HHHH', 29, 100, 0, 0))
        args = ['-lc' if shell == '/bin/bash' else '-c', 'exec cmst-installer']
        os.execve(shell, [shell] + args, env)
    try:
        for keys, expected in [('', './cmst  (current folder)'), *steps, ('q', '\x1b[?1049l')]:
            if keys:
                os.write(fd, keys.encode())
            deadline = time.monotonic()+6
            output = b''
            while time.monotonic() < deadline:
                if not select.select([fd], [], [], .2)[0]:
                    continue
                data = os.read(fd, 65536)
                if not data:
                    break
                output += data
                if expected.encode() in output:
                    break
            assert expected.encode() in output, (shell, expected, output[-500:])
    finally:
        os.close(fd)
        os.waitpid(pid, 0)

for shell in ['/bin/zsh', '/bin/bash', shutil.which('fish')]:
    if not shell:
        continue
    with tempfile.TemporaryDirectory() as folder:
        home = Path(folder) / 'Home with spaces'
        env = dict(os.environ, HOME=str(home), SHELL=shell, ZDOTDIR=str(home),
                   PATH='/usr/bin:/bin:/usr/sbin:/sbin',
                   XDG_CONFIG_HOME=folder+'/config', XDG_DATA_HOME=folder+'/data',
                   XDG_CACHE_HOME=folder+'/cache')
        a,b = home/'First Folder',home/'second'
        a.mkdir(parents=True)
        b.mkdir()
        kit = Path(folder)/'Installer folder'
        (kit/'build').mkdir(parents=True)
        shutil.copy2(app, kit/'build/cmst')
        for name in ['cmst-installer', 'Enable cmst-installer.command', 'Install CMST.command']:
            shutil.copy2(root/name, kit/name)
        shutil.copytree(root/'installer', kit/'installer')
        command = [str(kit/'Enable cmst-installer.command')]
        for _ in range(2):
            subprocess.run(command, cwd=b, env=env, check=True, stdout=subprocess.DEVNULL)
        shutil.rmtree(kit)
        assert not (b/'cmst').exists()
        run(shell, env, a, [('\r','Installed. Run ./cmst'), ('2\r','Verified.'),
                            ('3\r','Installed. Run ./cmst'), ('5\rn','Cancelled.')])
        assert (a/'cmst').read_bytes() == binary
        run(shell, env, b, [('\r','Installed. Run ./cmst')])
        assert (b/'cmst').read_bytes() == binary
        run(shell, env, a, [('5\ry','Removed ./cmst.')])
        assert not (a/'cmst').exists() and not (a/'.cmst-install').exists()
        assert (b/'cmst').read_bytes() == binary
        (a/'cmst').symlink_to(b/'cmst')
        run(shell, env, a, [('\r','Setup failed.')])
        assert (a/'cmst').is_symlink()
        (b/'cmst').write_text('replacement')
        run(shell, env, b, [('\r','Setup failed.')])
        assert (b/'cmst').read_text() == 'replacement'
        assert not (home/'.local/bin/transtart').exists()
        assert not list(home.glob('**/.cmst-stage.*'))
        print(shell,'current-directory install passed')
