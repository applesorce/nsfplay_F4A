#!/usr/bin/env python3
# Random F4A script: python3 gen_f4a_script.py OUT.txt DATA.bin SEED
import random, sys
out, data, seed = sys.argv[1], sys.argv[2], int(sys.argv[3])
rnd = random.Random(seed)
units = 64                               # 2 KB of data
open(data, 'wb').write(bytes(rnd.randrange(256) for _ in range(units * 32)))
L = ['d ' + data, 'w 01 C0']
cur = [0, units - 1]
def w(r, v): L.append('w %02X %02X' % (r, v & 255))
for _ in range(120):
    k = rnd.randrange(10)
    if k == 0:
        a = rnd.randrange(units - 1); b = min(units - 1, a + rnd.choice([0, 0, 1, 2, 5, rnd.randrange(units)]))
        w(2, a); w(3, 0); w(4, b); w(5, 0); cur[0], cur[1] = a, b
    elif k == 1:
        d = rnd.choice([rnd.randrange(65536), rnd.randrange(4096), 0xFFFF, 0x8000, 0x1000, 0xF000])
        w(9, d); w(10, d >> 8)
    elif k == 2:
        w(11, rnd.choice([0, 255, rnd.randrange(256)]))
    elif k == 3:
        l = rnd.choice([rnd.randrange(units), rnd.randrange(8), 63, rnd.randint(cur[0], cur[1]), rnd.randint(cur[0], cur[1])]); w(12, l); w(13, 0)
    elif k == 4:
        w(0, rnd.choice([0x80, 0x90, 0x80, 0x90, 0x01, 0x00]))
    else:
        L.append('t %d' % rnd.choice([1, 7, 50, 300, 900, 2000]))
w(0, 0x90); L.append('t 600')
open(out, 'w').write('\n'.join(L) + '\n')
