"""Hold a game-bound test input for long enough for AC2's polled input loop."""
import argparse
import ctypes as C
from ctypes import wintypes as W
from pathlib import Path
import time

user = C.WinDLL("user32", use_last_error=True)
kernel = C.WinDLL("kernel32", use_last_error=True)
class Keyboard(C.Structure):
    _fields_ = [("vk", W.WORD), ("scan", W.WORD), ("flags", W.DWORD),
                ("time", W.DWORD), ("extra", C.c_size_t)]
class Mouse(C.Structure):
    _fields_ = [("x", W.LONG), ("y", W.LONG), ("data", W.DWORD),
                ("flags", W.DWORD), ("time", W.DWORD), ("extra", C.c_size_t)]
class Payload(C.Union):
    _fields_ = [("keyboard", Keyboard), ("mouse", Mouse)]
class Input(C.Structure):
    _fields_ = [("kind", W.DWORD), ("payload", Payload)]
user.GetForegroundWindow.restype = W.HWND
user.GetWindowThreadProcessId.argtypes = [W.HWND, C.POINTER(W.DWORD)]
kernel.OpenProcess.restype = W.HANDLE
kernel.QueryFullProcessImageNameW.argtypes = [W.HANDLE, W.DWORD, W.LPWSTR, C.POINTER(W.DWORD)]
kernel.CloseHandle.argtypes = [W.HANDLE]
def is_game():
    pid = W.DWORD()
    user.GetWindowThreadProcessId(user.GetForegroundWindow(), C.byref(pid))
    handle = kernel.OpenProcess(0x1000, False, pid.value)
    if not handle:
        return False
    name = C.create_unicode_buffer(1024)
    size = W.DWORD(len(name))
    try:
        return bool(kernel.QueryFullProcessImageNameW(handle, 0, name, C.byref(size))) and Path(name.value).resolve() == (Path(__file__).resolve().parents[2] / "AssassinsCreedIIGame.exe")
    finally:
        kernel.CloseHandle(handle)
keys = {"pause":0x01,"up":0x148,"down":0x150,"menu-left":0x14b,"menu-right":0x14d,"enter":0x1c}
def emit(scan, release=False):
    event = Input(1, Payload(keyboard=Keyboard(0,scan & 255,8 | (1 if scan > 255 else 0) | (2 if release else 0),0,0)))
    if user.SendInput(1,C.byref(event),C.sizeof(event)) != 1:
        raise C.WinError(C.get_last_error())
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("key",choices=keys)
parser.add_argument("--seconds",type=float,default=.18)
options=parser.parse_args()
if not 0.05 <= options.seconds <= 3 or not is_game():
    raise SystemExit("AC2 must have focus and the hold must be 0.05 to 3 seconds.")
emit(keys[options.key])
try:
    end=time.monotonic()+options.seconds
    while time.monotonic()<end and is_game():
        time.sleep(.01)
finally:
    emit(keys[options.key],True)
