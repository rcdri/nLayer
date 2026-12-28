#!/usr/bin/env python3
"""nLayer in the emulator (rcdri/firebird-agentic). NSPIRE_EMU: its folder agentic/; NLAYER_BUILD: the build; NLAYER_START: a snapshot at TI-OS's home
screen; optional NTUNE_START (nTune resident) and NDRIVE_START (nDrive resident). python3 tests/emu.py [test ...]"""
import os, shutil, subprocess, sys, tempfile, traceback
KIT = os.environ.get('NSPIRE_EMU', os.path.expanduser('~/nspire/emu'))
BUILD = os.path.abspath(os.environ.get('NLAYER_BUILD', 'build'))
sys.path.insert(0, KIT); os.chdir(KIT)
from emu import *
START = os.environ.get('NLAYER_START', os.path.join(KIT, 'calc/ndless_inst.snap'))
OUT = os.environ.get('NLAYER_OUT', '/tmp/nlayer'); os.makedirs(OUT, exist_ok=True)
PANEL = (24, 26, 32)
near = lambda a, b, d=22: all(abs(x - y) <= d for x, y in zip(a, b))

class Calc(Emu):
    def __init__(self, name, snap=START, **k):
        self.log_file = os.path.join(OUT, name + '.log'); self.name = name; self.pics = []
        super().__init__(snap, cwd=KIT, log=self.log_file, **{'mhz': 396, **k}); self.wait(500)
    def pic(self): im = self.image(); self.pics.append(im); return im
    def install(self, prog, build=BUILD, wait=1800):
        assert self.put(f'{build}/{prog}.tns', f'/Examples/{prog}.tns'), 'the file did not arrive'
        self.wait(500); self.key('enter'); self.wait(wait)
    def ctrl(self, k): self.chord('ctrl', k); self.wait(450)
    def hello(self): return near(self.pic().getpixel((250, 88)), PANEL)          # the popups are there
    def watch(self): return near(self.pic().getpixel((230, 100)), PANEL)
    def clock(self):                                                            # the clock at the top is there
        im = self.pic(); return any(near(im.getpixel((x, 8)), c, 30) for c in (PANEL, (70, 150, 255)) for x in (135, 136, 185)) and im.getpixel((134, 6)) != im.getpixel((100, 6))
    def same(self, a, b, top=17):                                               # two pictures, without the bar at the top
        return a.crop((0, top, 320, 240)).tobytes() == b.crop((0, top, 320, 240)).tobytes()
    def done(self):
        log = open(self.log_file, errors='replace').read()
        bad = [l for l in log.split('\n') if any(w in l for w in ('[CRASH', '[RESET', '[CACHE', '[stuck', 'EMULATOR ERROR'))]
        assert not bad, bad[0][:300]

def basics(c):
    """a popup opens and closes anywhere in TI-OS and leaves the screen as it was"""
    c.install('hello'); assert c.hello(); c.key('a'); c.wait(500); assert not c.hello()
    for go in (['on'], ['on', 'a'], ['on', 'b'], ['on', '1', '3'], ['on', '1', '4', 'menu'], ['esc', 'esc', 'on', '2']):
        for k in go: c.key(k); c.wait(1500)
        before = c.pic(); c.ctrl('doc'); assert c.hello(), f'no popup after {go}'
        c.key('3'); c.wait(500); after = c.pic()
        diff = sum(a != b for a, b in zip(before.convert('L').crop((0, 26, 320, 240)).tobytes(), after.convert('L').crop((0, 26, 320, 240)).tobytes()))
        assert diff < 400, f'{diff} pixels are different after {go}'            # a blinking cursor is allowed
        c.key('esc'); c.wait(300)
def two(c):
    """two programs side by side: one's popup, the other's clock, and both hotkeys"""
    c.install('hello'); c.key('a'); c.wait(400); c.install('clock'); assert c.clock()
    for _ in range(3):
        c.ctrl('doc'); assert c.hello(); c.ctrl('menu'); assert not c.watch() or c.hello(); c.key('esc'); c.wait(500)
        c.ctrl('menu'); assert c.watch(); c.key('enter'); c.wait(300); c.key('esc'); c.wait(500); assert c.clock()
def unload(c):
    """Del unloads; the memory comes back; the task waits for the next program; again and again"""
    free = []
    for i in range(6):
        c.install('clock'); assert c.clock(); c.ctrl('menu'); assert c.watch(); c.key('del'); c.wait(1500); assert not c.clock()
        free.append(c.peek(c.peek(0x113260e8) + 0x2c))
    print('   free after each:', free)
    assert free[1] - free[-1] < 4000, 'memory is lost'
    assert c.cmd('tasks').count('nLayer') == 1
def update(c):
    """another build replaces the one that runs, without a restart; the same one again only opens"""
    c.install('hello'); c.key('a'); c.wait(500)
    c.install('hello'); assert c.hello(); was = c.pics[-1]; c.key('a'); c.wait(500)     # the resident one's popup
    d = tempfile.mkdtemp(); b = open(f'{BUILD}/hello.tns', 'rb').read(); i = b.find(b'Hello from nLayer'); assert i > 0
    open(f'{d}/hello.tns', 'wb').write(b[:i] + b'Salut from nLayer' + b[i + 17:])
    c.install('hello', d); assert c.hello()
    assert c.pics[-1].crop((60, 90, 260, 110)).tobytes() != was.crop((60, 90, 260, 110)).tobytes(), 'still the old one'
    c.key('del'); c.wait(1000); c.ctrl('doc'); assert not c.hello(); shutil.rmtree(d)
def corner(c):
    """the pointer rests in the corner: the panel opens"""
    c.install('clock'); c.key('on'); c.wait(1000); c.wake(); c.move_to(1, 2, tol=1); c.wait(1600); assert c.watch(); c.key('esc'); c.wait(500); assert not c.watch()
    c.wake(); c.move_to(160, 120); c.move_to(1, 2, tol=1); c.wait(1600); assert c.watch(); c.key('esc'); c.wait(500)
def link(c):
    """a computer copies a file while a popup is open"""
    c.install('hello'); c.key('a'); c.wait(400); c.ctrl('doc'); assert c.hello()
    for i in range(3): assert c.put(f'{BUILD}/clock.tns', f'/Examples/x{i}.tns'), i
    c.wait(500); c.pic(); g = os.path.join(OUT, 'back.tns'); assert c.get('/Examples/x1.tns', g); assert open(g, 'rb').read() == open(f'{BUILD}/clock.tns', 'rb').read()
    c.key('esc'); c.wait(800); c.pic(); c.key('esc'); c.wait(600); c.ctrl('doc'); assert c.hello()
def standby(c):
    """Ctrl+On with the popup open: it closes, the calculator sleeps, and everything is there afterwards"""
    c.install('clock'); c.key('on'); c.wait(800); c.ctrl('menu'); assert c.watch(); c.cmd('unplug'); c.wait(1500); c.switch_off(); c.wait(4000); assert c.asleep(), 'awake'
    c.key('on'); c.wait(3000); c.pic(); c.key('on'); c.wait(1200); assert c.clock(); c.ctrl('menu'); assert c.watch(); c.key('esc'); c.wait(500)
def crowd(c):
    """keys hit at random for a while, with both programs there"""
    import random
    r = random.Random(5); c.install('hello'); c.key('a'); c.wait(300); c.install('clock')
    ks = ['doc', 'menu', 'esc', 'enter', 'tab', 'on', 'up', 'down', 'left', 'right', '1', '2', '3', '4', 'a', 'b', 'x', 'del', 'click', 'ctrl', 'shift', 'var', 'space']
    for i in range(150):
        k = r.choice(ks)
        if k in ('ctrl', 'shift'): c.chord(k, r.choice(['doc', 'menu', 'doc', 'menu', 'dot', 'space']))
        else: c.key(k)
        c.wait(r.choice((20, 100, 400, 900)))
        if i % 25 == 24: c.pic()
    for _ in range(4): c.key('esc'); c.wait(400)
    c.key('on'); c.wait(1500); c.pic()
def beside(c):
    """another framework's program was there first: both work"""
    c.cmd('plug none'); c.wait(3000); c.cmd('portoff'); c.wait(1500)
    c.install('clock'); c.key('on'); c.wait(800); assert c.clock(); c.ctrl('menu'); assert c.watch(); c.wait(3000); assert c.watch(); c.key('esc'); c.wait(500); assert c.clock()
    c.install('hello'); c.key('a'); c.wait(500); c.ctrl('doc'); assert c.hello(); c.key('del'); c.wait(1200); c.ctrl('doc'); assert not c.hello(); assert c.clock()
def files(c):
    """files and memory in both tasks at the same time"""
    c.install('files'); c.key('on'); c.wait(1000)
    for k in ('2', 'down', 'down', 'right', 'on', '1', '1', 'esc', 'on') * 2: c.key(k); c.wait(700)
    for _ in range(40):
        im = c.image(); ok = all(near(im.getpixel((x, 236)), (0, 220, 0)) for x in (5, 95, 105, 195))
        if ok: break
        c.wait(500)
    im = c.pic(); assert ok, [im.getpixel((x, 236)) for x in (5, 95, 105, 195)]
def after(c):
    """other frameworks' programs come after nLayer: nDrive, then nTune"""
    c.install('clock'); c.install('hello'); c.key('a'); c.wait(400)
    for f in (os.environ.get('NDRIVE'), os.environ.get('NTUNE')):
        if not f: continue
        assert c.put(f, '/Examples/other.tns'); c.wait(500); c.key('enter'); c.wait(5000); c.pic(); c.key('esc'); c.wait(300); c.key('esc'); c.wait(300); c.key('on'); c.wait(1500); c.pic()
    assert c.clock(); c.ctrl('menu'); assert c.watch(); c.key('esc'); c.wait(600); c.ctrl('doc'); assert c.hello(); c.key('del'); c.wait(1000); c.ctrl('doc'); assert not c.hello(); assert c.clock()

def places(c):
    """the home clock: only on the home screen, under its menus, and nothing of it stays behind"""
    card = lambda im: im.getpixel((100, 150)); blue = lambda: near(card(c.pic()), (17, 48, 115))
    c.install('home'); c.cmd('unplug'); c.wait(800); assert not blue(); c.key('on'); c.wait(1500); assert blue()
    c.key('5'); c.wait(1000); assert near(card(c.pic()), (255, 255, 255)), 'the menu is not on top'; c.key('esc'); c.wait(800); assert blue()
    for k in ('a', '2', '1'): c.key(k); c.wait(2000); assert near(card(c.pic()), (255, 255, 255)) or not blue(), k; c.key('esc'); c.wait(500); c.key('on'); c.wait(1500); assert blue(), k
def touch(c):
    """buttons on a layer, typing into one, and TI-OS gets what is not for them"""
    view = lambda: c.mem(c.peek(c.peek(0x113c66cc) + 0x6e4) + 0x1c, 1)[0]
    def click(px, py, **k): c.wake(); assert c.move_to(px, py); c.wait(100); c.press(**k); c.wait(500); return c.pic()
    c.install('home'); c.install('note'); c.cmd('unplug'); c.wait(800); c.key('on'); c.wait(1500)
    blank = c.pic(); a = click(100, 115); assert a.crop((20, 130, 150, 150)).tobytes() != blank.crop((20, 130, 150, 150)).tobytes(), 'no stopwatch'
    click(48, 140); c.wait(1000); b = c.pic(); c.wait(500); assert b.crop((15, 105, 120, 128)).tobytes() != c.pic().crop((15, 105, 120, 128)).tobytes(), 'it does not run'
    c.wake(); c.move_to(90, 125); click(48, 140, x=2200); b = c.pic(); c.wait(500); assert b.crop((15, 105, 120, 128)).tobytes() == c.pic().crop((15, 105, 120, 128)).tobytes(), 'the edge of the pad did not stop it'
    click(150, 220)
    for k in ('a', 'b', '2', 'del', '1'): c.key(k); c.wait(150)
    assert view() == 0, 'TI-OS got a key'; c.pic(); c.key('esc'); c.wait(800)
    c.key('a'); c.wait(1500); assert view() == 2, 'TI-OS does not get its keys back'
    c.key('on'); c.wait(1500); click(220, 82); c.wait(1500); assert view() == 4, 'TI-OS does not get its clicks'
    g = os.path.join(OUT, 'note.txt'); assert c.get('/ndless/note.txt.tns', g) and open(g).read() == 'ab1', open(g).read()
def slow(c):
    """a tick that does not end is unloaded when it does, and TI-OS can be used until then"""
    view = lambda: c.mem(c.peek(c.peek(0x113c66cc) + 0x6e4) + 0x1c, 1)[0]
    free = lambda: c.peek(c.peek(0x113260e8) + 0x2c)
    c.install('slow'); c.key('on'); c.wait(1500); c.ctrl('doc'); a = free(); c.wait(1000); c.key('a'); c.wait(1200); assert view() == 2, 'TI-OS stands still'
    c.key('on'); c.wait(21000); b = free(); print('   came back:', b - a); assert b - a > 30000, 'still loaded'
def keys(c):
    """the keys go to the layer that was clicked last, whichever program came first"""
    view = lambda: c.mem(c.peek(c.peek(0x113c66cc) + 0x6e4) + 0x1c, 1)[0]
    c.install('note'); c.install('home'); c.cmd('unplug'); c.wait(800); c.key('on'); c.wait(1500)
    for x, y in ((150, 220), (100, 110)): c.wake(); assert c.move_to(x, y); c.wait(100); c.press(); c.wait(400); c.pic()
    c.key('a'); c.wait(1500); assert view() == 2, 'the note still has the keys'

TESTS = {'slow': (slow, START), 'keys': (keys, START), 'touch': (touch, START), 'places': (places, START), 'files': (files, START), 'after': (after, START), 'basics': (basics, START), 'two': (two, START), 'unload': (unload, START), 'update': (update, START), 'corner': (corner, START), 'link': (link, START),
         'standby': (standby, START), 'crowd': (crowd, START), 'ntune': (beside, os.environ.get('NTUNE_START')), 'ndrive': (beside, os.environ.get('NDRIVE_START'))}
def run(name):
    fn, snap = TESTS[name]
    if not snap: print(f'-- {name}: no snapshot for it'); return True
    c = Calc(name, snap); why = None
    try: fn(c); c.done()
    except Exception as e: why = f'{type(e).__name__}: {e} (line {traceback.extract_tb(e.__traceback__)[-1].lineno})'
    try:
        if c.pics: sheet(c.pics, os.path.join(OUT, name + '.png'), 5)
        c.quit()
    except Exception: pass
    print(('ok ' if not why else 'BAD'), name, why or '', flush=True); return not why
if __name__ == '__main__':
    bad = [n for n in (sys.argv[1:] or TESTS) if not run(n)]
    sys.exit(bool(bad))
