# Compile dist/MeshLinkPC.exe : python app/build-windows.py
# Il faut Python avec le paquet ziglang (pip install ziglang) et les sources de LVGL 9.3.0, dossier donne par LVGL_DIR.
import glob, os, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace('\\', '/')
os.chdir(ROOT)
LV = os.environ.get('LVGL_DIR', ROOT + '/_build/sim/lvgl').replace('\\', '/')
own = ROOT + '/_build/sim-tools/Scripts/python-zig.exe'
ZIG = [own] if os.path.exists(own) else [sys.executable, '-m', 'ziglang']
OBJ = '_build/app/win'
os.makedirs(OBJ, exist_ok=True); os.makedirs('dist', exist_ok=True)
FLAGS = ['-target', 'x86_64-windows-gnu', '-O2', '-w', '-fno-sanitize=undefined', '-DLV_CONF_INCLUDE_SIMPLE', '-DUNICODE', '-D_WIN32_WINNT=0x0A00', '-Iapp/core', '-I' + LV, '-I' + LV + '/src', '-Ifirmware/radioface', '-DFONT_DIR="' + ROOT + '/app/core/fonts"']
src = [x.replace('\\', '/') for x in glob.glob(LV + '/src/**/*.c', recursive=True) if 'nuttx' not in x] + [x.replace('\\', '/') for x in glob.glob('firmware/radioface/*.c') + glob.glob('app/core/*.c') + glob.glob('app/core/*.cpp') + ['firmware/radioface/RadioFace.cpp', 'firmware/radioface/FacePages.cpp', 'firmware/radioface/FaceMore.cpp', 'firmware/radioface/FaceTide.cpp', 'firmware/radioface/FaceVoice.cpp', 'firmware/radioface/FaceWrite.cpp', 'app/windows/main.cpp', 'app/windows/Update.cpp']]
newest = max(os.path.getmtime(x) for x in glob.glob('app/core/*.h') + glob.glob('app/windows/*.h') + glob.glob('firmware/radioface/*.h'))
objs = []
def one(s):
    o = OBJ + '/' + s.replace(ROOT, '').replace('/', '_').replace(':', '').replace('.', '_') + '.o'
    objs.append(o)
    if os.path.exists(o) and os.path.getmtime(o) > max(os.path.getmtime(s), newest if s.endswith('.cpp') else os.path.getmtime('app/core/lv_conf.h')): return ''
    r = subprocess.run(ZIG + (['c++', '-std=c++20'] if s.endswith('.cpp') else ['cc']) + FLAGS + ['-c', s, '-o', o], capture_output=True, text=True)
    return s + '\n' + r.stderr if r.returncode else ''
with ThreadPoolExecutor(os.cpu_count()) as p: bad = [x for x in p.map(one, src) if x]
if bad: sys.exit('\n'.join(bad)[:6000])
r = subprocess.run(ZIG + ['rc', '/fo', OBJ + '/app.res', '--', 'app/windows/app.rc'], capture_output=True, text=True)
if r.returncode: sys.exit(r.stderr[:3000])
open(OBJ + '/l.rsp', 'w').write('\n'.join(objs))
r = subprocess.run(ZIG + ['c++', '-target', 'x86_64-windows-gnu', '-municode', '-s', '-Wl,--subsystem,windows', '@' + OBJ + '/l.rsp', OBJ + '/app.res', '-o', OBJ + '/MeshLinkPC.exe'] + ['-l' + x for x in 'ws2_32 iphlpapi winhttp bcrypt winmm dwmapi shell32 ole32 uuid gdi32 user32 advapi32'.split()], capture_output=True, text=True)
if r.returncode: sys.exit(r.stderr[:4000])
if '--essai' not in sys.argv: shutil.copy(OBJ + '/MeshLinkPC.exe', 'dist/MeshLinkPC.exe')
print('OK', os.path.getsize(OBJ + '/MeshLinkPC.exe'))
