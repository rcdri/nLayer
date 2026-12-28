#!/usr/bin/env python3
"""patterns.inc for probe.c, from a TI-OS whose addresses are known: mkpatterns.py os.bin (memory from 0x10000000 on) source files... extra.txt > patterns.inc
Takes every address of TI-OS's that the sources name. Code: the instructions there, without what differs between builds (where branches and
loads go, constants). Data: a place in the code that loads the address."""
import re, sys
import numpy as np
BASE = 0x10000000
img = np.frombuffer(open(sys.argv[1], 'rb').read(), '<u4'); END = BASE + 4 * len(img); CODE_END = 0x10b00000
w = lambda a: int(img[(a - BASE) >> 2])
src = {}
for f in sys.argv[2:]:
    t = re.sub(r'/\*.*?\*/|//[^\n]*', ' ', open(f).read(), flags=re.S)
    for m in re.finditer(r'\b0x(1[01][0-9a-fA-F]{6})u?\b', t):
        a = int(m[1], 16)
        if not a & 3 and (0x10000000 < a < CODE_END or 0x10c00000 <= a < 0x11500000): src.setdefault(a, set()).add(f.split('/')[-1].split('.')[0])
is_ldr = (img & 0x0f7f0000) == 0x051f0000                                      # ldr rX, [pc, #+-imm]
at = np.nonzero(is_ldr)[0].astype(np.int64); imm = (img[at] & 0xfff).astype(np.int64)
tgt = at * 4 + 8 + np.where(img[at] & 0x00800000, imm, -imm)
ok = (tgt >= 0) & (tgt < len(img) * 4) & (tgt % 4 == 0); at, tgt = at[ok], tgt[ok] // 4
pool = np.zeros(len(img), bool); pool[tgt] = True
mask = np.full(len(img), 0xffffffff, np.uint32)
mask[(img & 0x0e000000) == 0x0a000000] = 0xff000000
mask[is_ldr] = 0xff7ff000
mask[pool] = 0
val = img & mask
def count(i, n):
    """how often do the N words from index I on, masked, come up?"""
    full = [k for k in range(n) if mask[i + k] == 0xffffffff] or [k for k in range(n) if mask[i + k]]
    if not full: return 99
    k0 = min(full, key=lambda k: freq.get(int(img[i + k]), 0)) if len(full) > 1 else full[0]
    c = np.nonzero((img & mask[i + k0]) == val[i + k0])[0] - k0; c = c[(c >= 0) & (c < len(img) - n)]
    for k in range(n):
        if mask[i + k]: c = c[(img[c + k] & mask[i + k]) == val[i + k]]
    return len(c)
u, n_ = np.unique(img, return_counts=True); freq = dict(zip(u.tolist(), n_.tolist()))
out, lost = [], []
for a, who in sorted(src.items()):
    who = '+'.join(sorted(who)); i = (a - BASE) >> 2
    if a < CODE_END and not pool[i]:
        for n in (12, 16, 24, 32, 48):
            if count(i, n) == 1: out.append((a, who, i, n, -1)); break
        else: lost.append((a, who))
        continue
    lits = at[img[tgt] == a] if a >= 0x11000000 or not pool[i] else at[tgt == i]
    if a < CODE_END: lits = lits[:0]
    for j in lits[:400]:                                                        # a window around the load
        done = False
        for n, back in ((16, 4), (16, 10), (24, 8), (32, 12), (32, 24)):
            s = int(j) - back
            if s >= 0 and count(s, n) == 1: out.append((a, who, s, n, back)); done = True; break
        if done: break
    else:
        if not (a < CODE_END and pool[i]): lost.append((a, who))
print('/* made by mkpatterns.py */\nstatic const uint32_t words[][2] = {      /* mask, value */')
k = 0; items = []
for a, who, s, n, load in out:
    print(' ' + ' '.join(f'{{0x{int(mask[s + q]):x},0x{int(val[s + q]):x}}},' for q in range(n))); items.append((a, who, k, n, load)); k += n
print('};\nstatic const Pattern patterns[] = {   /* there, who wants it, first word, how many, which of them loads it (-1: it begins there) */')
for a, who, k, n, load in items: print(f' {{0x{a:x}, "{who}", {k}, {n}, {load}}},')
print('};')
print(len(out), 'patterns', k, 'words; without one:', [(hex(a), b) for a, b in lost], file=sys.stderr)
