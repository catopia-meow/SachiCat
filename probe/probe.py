import base64, ctypes, io, json, os, pathlib, subprocess, sys, time, winreg
import obsws_python as obs
from PIL import Image, ImageGrab
here = pathlib.Path(__file__).parent.resolve()
root = here / 'obs'
cfg = root / 'config/obs-studio'
(cfg / 'plugin_config/obs-websocket').mkdir(parents=True, exist_ok=True)
(cfg / 'plugin_config/obs-websocket/config.json').write_text(json.dumps(dict(
    alerts_enabled=False, auth_required=False, first_load=False, server_enabled=True, server_port=4455, server_password='x')))
for f in ('global.ini', 'user.ini'):
    (cfg / f).write_text('[General]\nFirstRun=true\nPre31Migrated=true\n')
u = ctypes.windll.user32
OLD, NEW = 'KuroCatOverlayWindowClass', 'KuroCatChromeCaptureWindowClass'
def cls():
    return [c for c in (OLD, NEW) if u.FindWindowW(c, None)]
def green(on):
    k = winreg.CreateKey(winreg.HKEY_CURRENT_USER, r'Software\KuroCat')
    winreg.SetValueEx(k, 'GreenScreenCapture', 0, winreg.REG_DWORD, int(on))
def start(name):
    p = subprocess.Popen([str(here / name), '--no-elevate']); time.sleep(6); return p
def stop(p):
    subprocess.run(['taskkill', '/F', '/PID', str(p.pid)]); time.sleep(1.5)
o = subprocess.Popen([str(root / 'bin/64bit/obs64.exe'), '--portable', '--multi', '--disable-updater', '--disable-shutdown-check', '--verbose'], cwd=root / 'bin/64bit')
for i in range(40):
    time.sleep(2)
    try: c = obs.ReqClient(host='localhost', port=4455, password='', timeout=15); v = c.get_version().obs_version; break
    except Exception as e: err = e
else:
    ImageGrab.grab().save(here / 'desktop.png'); sys.exit(f'no OBS: {err}')
print('OBS', v)
ImageGrab.grab().save(here / 'desktop0.png')
scene = c.get_current_program_scene().current_program_scene_name
def report(tag, src):
    s = c.get_source_active(src)
    try:
        d = c.get_source_screenshot(src, 'png', None, None, -1).image_data
    except Exception as e:
        print(f'{tag}: no picture ({e})'); return
    im = Image.open(io.BytesIO(base64.b64decode(d.split(',')[1]))).convert('RGBA'); im.save(here / f'{tag}.png')
    px = list(im.getdata()); n = len(px)
    print(f'{tag}: {im.size} clear {sum(p[3] == 0 for p in px)/n:.0%} opaque-black {sum(p == (0,0,0,255) for p in px)/n:.0%} '
          f'green {sum(p == (0,255,0,255) for p in px)/n:.0%} alpha-not-255 {sum(p[3] != 255 for p in px)/n:.0%} colours {len(set(px))}')
def make(src, exe, method=0):
    c.create_input(scene, src, 'window_capture', dict(method=method), True)
    items = c.get_input_properties_list_property_items(src, 'window').property_items
    mine = [i for i in items if 'SachiCat' in i['itemName'] or 'KuroCat' in i['itemValue']]
    print('  listed:', mine)
    if exe == 'edge': mine = [i for i in items if 'msedge' in i['itemValue']]
    if mine: c.set_input_settings(src, dict(window=mine[0]['itemValue'], method=method), True)
    time.sleep(5)
subprocess.run(['taskkill', '/F', '/IM', 'msedge.exe'], capture_output=True)
from ctypes import wintypes
def hover():
    h = u.FindWindowW(NEW, None); r = wintypes.RECT(); u.GetWindowRect(h, ctypes.byref(r)); x, y = (r.left + r.right) // 2, r.top + (r.bottom - r.top) * 55 // 100
    u.SetCursorPos(x, y); time.sleep(1.5); print(f'  hovering: ex {u.GetWindowLongW(h, -20) & 0xffffffff:08x} enabled {bool(u.IsWindowEnabled(h))}')
    shots = []
    for i in range(4): shots.append(c.get_source_screenshot('new_auto', 'png', None, None, -1).image_data); time.sleep(.4)
    print('  different frames while hovering', len(set(shots)), 'of 4'); report('new_auto_hover', 'new_auto')
    u.SetCursorPos(5, 5); time.sleep(1.5); print(f'  left: ex {u.GetWindowLongW(h, -20) & 0xffffffff:08x} enabled {bool(u.IsWindowEnabled(h))}'); report('new_auto_after_hover', 'new_auto')
def setting(**kw):
    k = winreg.CreateKey(winreg.HKEY_CURRENT_USER, r'Software\KuroCat')
    for n, v in kw.items():
        if v is None:
            try: winreg.DeleteValue(k, n)
            except OSError: pass
        else: winreg.SetValueEx(k, n, 0, winreg.REG_DWORD, v)
def read(n):
    try: return winreg.QueryValueEx(winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\KuroCat'), n)[0]
    except OSError: return None
def frames(src):
    shots = []
    for i in range(4): shots.append(c.get_source_screenshot(src, 'png', None, None, -1).image_data); time.sleep(.4)
    print(f'  {src}: {len(set(shots))} different frames of 4')
def quit():
    u.PostMessageW(u.FindWindowW(OLD, None), 0x10, 0, 0); time.sleep(3)
def yellow(box):
    im = ImageGrab.grab(box).convert('RGB'); W, H = im.size; px = im.load()
    ring = [px[x, y] for y in range(H) for x in range(W) if min(x, y, W - 1 - x, H - 1 - y) < 15] # 12 px outside the cat window, 3 inside
    return sum(r > 200 and 130 < g < 230 and b < 110 for r, g, b in ring)
def desk():
    r = wintypes.RECT(); u.GetWindowRect(u.FindWindowW(OLD, None), ctypes.byref(r)); return (r.left - 12, r.top - 12, r.right + 12, r.bottom + 12)
setting(GreenScreenCapture=0, LiveCapture=None)
p = start('SachiCat-old.exe'); print('old', cls()); make('old_auto', 'old'); report('old_auto', 'old_auto')
print('--- upgrade over the running old version, live capture off')
q = start('SachiCat-new.exe'); print('old exited', p.poll() is not None, 'new running', q.poll() is None, cls()); make('off', 'new'); quit(); print('quit', q.poll() is not None)
print('--- transparent'); setting(LiveCapture=1); q = start('SachiCat-new.exe'); print(cls()); before = yellow(desk())
make('new_auto', 'new'); make('new_wgc', 'new', 2); report('new_auto', 'new_auto'); report('new_wgc', 'new_wgc'); frames('new_auto'); print('  yellow around the desktop cat', before, '->', yellow(desk()))
quit(); print('quit', q.poll() is not None); q = start('SachiCat-new.exe'); time.sleep(4); report('new_auto_after_restart', 'new_auto')
print('--- closed from Alt+Tab'); u.PostMessageW(u.FindWindowW(NEW, None), 0x10, 0, 0); time.sleep(2); print(cls(), 'running', q.poll() is None, 'LiveCapture', read('LiveCapture')); quit()
print('--- green'); setting(GreenScreenCapture=1, LiveCapture=None); q = start('SachiCat-new.exe'); time.sleep(4); print('on after an upgrade with green on', cls())
make('green_bitblt', 'new', 1); report('green_auto', 'new_auto'); report('green_wgc', 'new_wgc'); report('green_bitblt', 'green_bitblt'); frames('new_auto'); frames('green_bitblt')
print('--- green to transparent and hidden, while captured'); setting(GreenScreenCapture=0); quit(); q = start('SachiCat-new.exe'); time.sleep(4); report('back_to_transparent', 'new_auto')
quit(); print('quit', q.poll() is not None); setting(GreenScreenCapture=0)
o.terminate(); time.sleep(3)
for f in sorted((cfg / 'logs').glob('*.txt')):
    for l in f.read_text(encoding='utf-8', errors='replace').splitlines():
        if l.split(': ',1)[-1][:3] not in ('---','[ob') and any(w in l for w in ('CreateFor', 'StartCap', '0x8', 'window-capture', 'method', 'class:', 'WinRT', 'winrt', 'WGC', 'Windows Version', 'Adapter', 'D3D11', 'Capture', 'executable')): print('LOG', l)
