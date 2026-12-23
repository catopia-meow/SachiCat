import ctypes, pathlib, subprocess, sys, time
import uiautomation as a
u = ctypes.windll.user32; here = pathlib.Path(__file__).parent.resolve()
def cls(h):
    b = ctypes.create_unicode_buffer(99); u.GetClassNameW(h, b, 99); t = ctypes.create_unicode_buffer(99); u.GetWindowTextW(h, t, 99); return f'{b.value}/{t.value}'
fg = lambda: cls(u.GetForegroundWindow())
def names(c, depth=0, out=None):
    out = [] if out is None else out
    for x in c.GetChildren():
        if x.Name and x.ControlTypeName in ('ListItemControl', 'ButtonControl', 'TabItemControl'): out.append(x.Name[:40])
        if depth < 9: names(x, depth + 1, out)
    return out
def alttab():
    for i in range(6):
        r = alttab1()
        if any('App' in n for _, l in r for n in l): return i, r
    return 'empty', r
def alttab1():
    u.keybd_event(0x12, 0, 0, 0); time.sleep(.1); u.keybd_event(9, 0, 0, 0); time.sleep(.05); u.keybd_event(9, 0, 2, 0); time.sleep(2)
    out = []
    try:
        for w in a.GetRootControl().GetChildren():
            if w.ClassName in ('XamlExplorerHostIslandWindow', 'MultitaskingViewFrame', 'TaskSwitcherWnd', 'ForegroundStaging'): out.append((w.ClassName, names(w)))
    finally: u.keybd_event(0x1b, 0, 0, 0); u.keybd_event(0x1b, 0, 2, 0); time.sleep(.1); u.keybd_event(0x12, 0, 2, 0); time.sleep(.6)
    return out
def taskbar():
    t = a.WindowControl(searchDepth=1, ClassName='Shell_TrayWnd'); p = a.PaneControl(searchDepth=1, ClassName='Shell_TrayWnd')
    return [n for w in (t, p) if w.Exists(1) for n in names(w)]
def front(title):
    p = subprocess.Popen([sys.executable, str(here / 'front.py'), title]); time.sleep(2.2); h = u.FindWindowW(None, title); u.SwitchToThisWindow(h, True); time.sleep(.5); return p, h
for v in ('cat-new', 'cat-new-live'):
    print('===', v, flush=True)
    import winreg; winreg.SetValueEx(winreg.CreateKey(winreg.HKEY_CURRENT_USER, r'Software\KuroCat'), 'LiveCapture', 0, winreg.REG_DWORD, int(v.endswith('live')))
    x, hx = front('App A')
    c = subprocess.Popen([str(here / 'SachiCat-new.exe'), '--no-elevate']); time.sleep(5)
    print('front', fg()); print('alt-tab', alttab()); print('taskbar', taskbar(), flush=True)
    y, hy = front('App B'); y.kill(); time.sleep(.8); print('B closed ->', fg()); x.kill(); time.sleep(.8); print('A closed ->', fg())
    x, hx = front('App C'); print('alt-tab afterwards', alttab(), flush=True); x.kill(); c.kill(); time.sleep(.5)
