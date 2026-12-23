import ctypes, pathlib, subprocess, sys, time, winreg
from ctypes import wintypes
u = ctypes.windll.user32; here = pathlib.Path(__file__).parent.resolve()
u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
def name(h):
    b = ctypes.create_unicode_buffer(99); t = ctypes.create_unicode_buffer(99); u.GetClassNameW(h, b, 99); u.GetWindowTextW(h, t, 99); return f'{h} {b.value}/{t.value}'
fg = lambda: name(u.GetForegroundWindow())
def front(title):
    p = subprocess.Popen([sys.executable, str(here / 'front.py'), title]); time.sleep(2.5); h = u.FindWindowW(None, title); u.SwitchToThisWindow(h, True); time.sleep(.6); return p, h
def click(): u.mouse_event(2, 0, 0, 0, 0); time.sleep(.12); u.mouse_event(4, 0, 0, 0, 0); time.sleep(.8)
for exe, c in (('old', 'KuroCatOverlayWindowClass'), ('new', 'KuroCatOverlayWindowClass'), ('live', 'KuroCatOverlayWindowClass')):
    print(f'=== {exe}'); print('before start:', fg())
    try: winreg.DeleteKey(winreg.HKEY_CURRENT_USER, r'Software\KuroCat')
    except OSError as e: print('no old settings', e)
    winreg.SetValueEx(winreg.CreateKey(winreg.HKEY_CURRENT_USER, r'Software\KuroCat'), 'LiveCapture', 0, winreg.REG_DWORD, int(exe == 'live'))
    a, ha = front('App A'); b, hb = front('App B'); print('app in front before the cat starts:', fg())
    p = subprocess.Popen([str(here / 'SachiCat-old.exe' if exe == 'old' else 'SachiCat-new.exe'), '--no-elevate']); time.sleep(5); h = u.FindWindowW(c, None); print('cat', h, 'started, front:', fg())
    u.SwitchToThisWindow(hb, True); time.sleep(.5)
    for i in range(20): u.keybd_event(65, 0, 0, 0); time.sleep(.02); u.keybd_event(65, 0, 2, 0); time.sleep(.03)
    r = wintypes.RECT(); u.GetWindowRect(h, ctypes.byref(r)); x, y = (r.left + r.right) // 2, r.top + (r.bottom - r.top) * 55 // 100
    u.SetCursorPos(x, y); time.sleep(1); print('pointer on cat', u.WindowFromPoint(wintypes.POINT(x, y)) == h, 'front:', fg())
    click(); print('left click:', fg()); click(); print('second click:', fg())
    u.mouse_event(2, 0, 0, 0, 0)
    for i in range(12): u.SetCursorPos(x - i * 8, y); time.sleep(.03)
    u.mouse_event(4, 0, 0, 0, 0); time.sleep(.6); u.GetWindowRect(h, ctypes.byref(r)); print('drag:', fg(), 'cat left edge', r.left)
    u.SetCursorPos(5, 5); time.sleep(.5); u.ShowWindow(hb, 6); time.sleep(.8); print('B minimised:', fg())
    b.kill(); time.sleep(.8); print('B closed:', fg()); u.SwitchToThisWindow(ha, True); time.sleep(.5); print('A to front:', fg())
    m = u.FindWindowW('KuroCatChromeCaptureWindowClass', None)
    if m: u.SwitchToThisWindow(m, True); time.sleep(.6); print('capture window picked in Alt+Tab:', fg())
    u.SwitchToThisWindow(ha, True); time.sleep(.4); a.kill(); time.sleep(.8); print('A closed:', fg())
    u.PostMessageW(h, 0x10, 0, 0); time.sleep(2.5); print('cat quit', p.poll() is not None, fg())
    k = winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\KuroCat')
    for n in ('TodayKeys', 'PetCount', 'PosX'):
        try: print('  saved', n, winreg.QueryValueEx(k, n)[0])
        except OSError: print('  saved', n, 'none')
