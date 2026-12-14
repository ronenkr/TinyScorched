# Feature ablation: remove one feature at a time from a copy of tinyturbo.c and report the compressed size saving.
import subprocess, re, sys, os
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = open(os.path.join(ROOT, 'tinyturbo.c'), encoding='utf-8').read()
VC = os.path.join(ROOT, 'tools', 'vc.bat')
CFLAGS = '/Os /Oi /fp:fast /arch:IA32 ' + os.environ.get('ABL_CL', '')    # e.g. ABL_CL=/DSLIM
LINK = os.environ.get('ABL_LINK', '')                                  # e.g. ABL_LINK=/TINYIMPORT
MODE = os.environ.get('ABL_MODE', 'FAST')                              # e.g. ABL_MODE=VERYSLOW for exact sizes

def size(src):
    path = os.path.join(ROOT, 'build', 'abl.c')
    open(path, 'w', encoding='utf-8').write(src)
    cmd = (f'"{VC}" cl /nologo /c /GS- /Gy /GR- /W0 {CFLAGS} /Fobuild\\abl.obj build\\abl.c && '
           f'tools\\crinkler.exe /OUT:build\\abl.exe /SUBSYSTEM:WINDOWS /COMPMODE:{MODE} /UNSAFEIMPORT /REPLACEDLL:ole32=combase /TRANSFORM:CALLS {LINK} '
           f'kernel32.lib user32.lib gdi32.lib winmm.lib ole32.lib build\\abl.obj')
    out = subprocess.run(cmd, shell=True, cwd=ROOT, capture_output=True, text=True, errors='replace').stdout
    m = re.search(r'Final file size: (\d+)', out)
    if not m:
        print(out[-1500:]); return None
    return int(m.group(1))

def run(features):
    base = size(SRC)
    print(f'base {base}')
    for name, reps in features:
        s = SRC
        ok = True
        for a, b in reps:
            if s.count(a) != 1:
                print(f'  {name}: pattern not unique/found ({s.count(a)}): {a[:60]!r}'); ok = False; break
            s = s.replace(a, b)
        if ok:
            n = size(s)
            print(f'{name:28s} {n}  saves {base - n if n else "?"}')

if __name__ == '__main__':
    exec(open(sys.argv[1], encoding='utf-8').read())
