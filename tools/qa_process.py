"""Inspect only the independent QA runner, never another Vita3K instance."""
import os
from pathlib import Path


def live_pid(profile):
    path=profile/'run-pid.txt'
    if not path.is_file():return None
    if os.name!='nt':raise ValueError('The QA runner is a Windows process')
    import ctypes as c
    kernel=c.WinDLL('kernel32',use_last_error=True)
    kernel.OpenProcess.argtypes=[c.c_ulong,c.c_int,c.c_ulong];kernel.OpenProcess.restype=c.c_void_p
    kernel.GetExitCodeProcess.argtypes=[c.c_void_p,c.POINTER(c.c_ulong)]
    kernel.QueryFullProcessImageNameW.argtypes=[c.c_void_p,c.c_ulong,c.c_wchar_p,c.POINTER(c.c_ulong)]
    kernel.CloseHandle.argtypes=[c.c_void_p]
    pid=int(path.read_text());handle=kernel.OpenProcess(0x1000,False,pid)
    if not handle:
        if c.get_last_error()==87:return None
        raise c.WinError(c.get_last_error())
    try:
        code=c.c_ulong()
        if not kernel.GetExitCodeProcess(handle,c.byref(code)):raise c.WinError(c.get_last_error())
        if code.value!=259:return None
        size=c.c_ulong(32768);name=c.create_unicode_buffer(size.value)
        if not kernel.QueryFullProcessImageNameW(handle,0,name,c.byref(size)):raise c.WinError(c.get_last_error())
        expected=(profile/'runner/Vita3K.exe').resolve()
        return pid if Path(name.value).resolve()==expected else None
    finally:kernel.CloseHandle(handle)
