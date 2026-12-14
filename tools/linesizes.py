# Sum machine-code bytes per C source line from an MSVC /FAsc listing.
import re, sys, collections
src = open(sys.argv[2], encoding='utf-8', errors='replace').read().split('\n')
sizes = collections.Counter(); cur = None; func = None; fsz = collections.Counter()
for ln in open(sys.argv[1], encoding='latin-1'):
    m = re.match(r'^; (\d+)\s*:', ln)
    if m: cur = int(m.group(1)); continue
    m = re.match(r'^(_\w+)\s+PROC', ln)
    if m: func = m.group(1)
    m = re.match(r'^  ([0-9a-f]{5})\t((?:[0-9a-f]{2} ?)+)', ln)
    if m and cur:
        n = len(m.group(2).split()); sizes[cur] += n; fsz[func] += n
    elif re.match(r'^\t\t((?:[0-9a-f]{2} ?)+)$', ln) and cur:
        n = len(ln.split()); sizes[cur] += n; fsz[func] += n
print('per function:', sorted(fsz.items(), key=lambda x: -x[1]))
top = int(sys.argv[3]) if len(sys.argv) > 3 else 60
for l, s in sorted(sizes.items(), key=lambda x: -x[1])[:top]:
    print(f'{s:5d}  L{l:<4d} {src[l-1].strip()[:110]}')
