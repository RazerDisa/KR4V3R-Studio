"""Wait for a clean Studio exit and recheck the installer immediately before use."""
import ctypes as c
import hashlib
from pathlib import Path
import re
import subprocess
import sys
import os

def main():
    pid, name, digest = sys.argv[1:]
    root = Path(__file__).resolve().parents[1]
    if not re.fullmatch(r'[0-9a-f-]{36}\.exe', name) or not re.fullmatch(r'sha256:[a-f0-9]{64}', digest):
        raise ValueError()
    k = c.WinDLL('kernel32', use_last_error=True)
    k.OpenProcess.restype = c.c_void_p
    handle = k.OpenProcess(0x100000, False, int(pid))
    if handle:
        try:
            if k.WaitForSingleObject(c.c_void_p(handle), 120000) != 0:
                raise TimeoutError()
        finally:
            k.CloseHandle(c.c_void_p(handle))
    elif c.get_last_error() != 87:  # ERROR_INVALID_PARAMETER: process has already ended
        raise OSError()
    if not any(root.glob('unins*.exe')):
        raise RuntimeError()
    target = root/'config'/'studio-updates'/name
    with target.open('rb') as f:
        if 'sha256:'+hashlib.file_digest(f,'sha256').hexdigest() != digest:
            raise ValueError()
    os.environ.pop('KR4V3R_MODULE_TOKEN',None)
    subprocess.Popen([str(target),'/SP-','/SILENT','/NORESTART','/NOCLOSEAPPLICATIONS',
                      '/STUDIOAUTO=1','/DIR='+str(root)],cwd=root)
if __name__=='__main__':
    try:
        main()
    except Exception:
        c.windll.user32.MessageBoxW(None,'Не удалось запустить обновление. Откройте Studio и повторите проверку через меню «Файл».','KR4V3R Studio',16)
        sys.exit(1)
