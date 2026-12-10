#!/usr/bin/env python3
"""mknsf_f4a.py: make a small NSF that plays the samples of a PVI through F4A ($41E0-$41EF).

  mknsf_f4a.py [--no-apu] in.pvi out.nsf [rounds]

Song 1   = demo: also plays an APU pulse arpeggio (C E G E, 16 frames per note) for level comparison; plays every non-empty PVI table entry in order (waits for EOS, then a short gap),
           and repeats the whole set `rounds` times (default 100), then stops.
Song n>1 = plays only the (n-1)-th non-empty entry once.
--no-apu = song 1 plays only F4A (no pulse arpeggio, $4015/$4000 untouched).
The (start, end) table of the entries is embedded in the NSF, because the 6502 cannot read the
PVI table. The F4A data itself is NOT in the NSF: supply it as the .PVI beside the NSF, or pack
both with nsfp_pack.
"""
import struct, sys

LOAD = 0x8000
GAP_FRAMES = 12          # pause between samples, in PLAY calls (about 0.2 s)
V_MODE, V_IDX, V_ROUND, V_GAP, V_FR = 0x00, 0x01, 0x02, 0x03, 0x04   # zero page variables

class Asm:
    def __init__(self): self.b = bytearray(); self.labels = {}; self.fix = []; self.abs_fix = []
    def label(self, n): self.labels[n] = len(self.b)
    def op(self, *bs): self.b.extend(bs)
    def abs_op(self, opc, target):            # absolute address of a label (patched later)
        self.b.append(opc); self.abs_fix.append((len(self.b), target)); self.b += b'\0\0'
    def br(self, opc, target):                # relative branch to a label
        self.b.append(opc); self.fix.append((len(self.b), target)); self.b.append(0)
    def done(self, table_addr):
        for pos, t in self.fix:
            d = self.labels[t] - (pos + 1)
            assert -128 <= d <= 127, t
            self.b[pos] = d & 255
        for pos, t in self.abs_fix:
            a = table_addr if t == 'table' else LOAD + self.labels[t]
            struct.pack_into('<H', self.b, pos, a)
        return self.b

def main():
    no_apu = '--no-apu' in sys.argv
    if no_apu: sys.argv.remove('--no-apu')
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    pvi = open(sys.argv[1], 'rb').read()
    rounds = int(sys.argv[3]) if len(sys.argv) == 4 else 100
    if pvi[:4] != b'PVI2' or len(pvi) < 0x210:
        sys.exit('not a PVI2 file')
    if not 1 <= rounds <= 255:
        sys.exit('rounds must be 1..255')
    delta = struct.unpack_from('<H', pvi, 8)[0]          # header default Delta-N
    entries = []
    for i in range(128):
        s, e = struct.unpack_from('<HH', pvi, 0x10 + 4 * i)
        if e != 0:
            entries.append((s, e))
    N = len(entries)
    if not 1 <= N <= 63:
        sys.exit('need 1..63 entries (the code indexes the table with an 8-bit X)')

    a = Asm()
    # INIT: A = song number (0-based)
    a.label('init')
    a.op(0xC9, 0x00); a.br(0xF0, 'demo')                 # cmp #0 ; beq demo
    a.op(0x38, 0xE9, 0x01, 0x0A, 0x0A, 0xAA)             # sec ; sbc #1 ; asl a ; asl a ; tax   (X = (song-1)*4)
    a.op(0xA9, 0x00, 0x85, V_MODE)                       # single mode
    a.abs_op(0x20, 'setup'); a.abs_op(0x20, 'start'); a.op(0x60)
    a.label('demo')
    a.op(0xA9, 0x01, 0x85, V_MODE)                       # demo mode
    a.op(0xA9, 0x00, 0x85, V_IDX, 0x85, V_ROUND, 0x85, V_GAP)
    if not no_apu:
        a.op(0xA9, 0xFF, 0x85, V_FR)                     # frame counter (first PLAY wraps to 0)
        a.op(0xA9, 0x01, 0x8D, 0x15, 0x40)               # $4015: enable pulse 1
        a.op(0xA9, 0xBC, 0x8D, 0x00, 0x40)               # $4000: duty 50%, const volume 12
    a.abs_op(0x20, 'setup'); a.op(0xA2, 0x00); a.abs_op(0x20, 'start'); a.op(0x60)
    # setup: pan (ignored by the emulator), Delta-N, level
    a.label('setup')
    a.op(0xA9, 0xC0, 0x8D, 0xE1, 0x41)
    a.op(0xA9, delta & 255, 0x8D, 0xE9, 0x41)
    a.op(0xA9, delta >> 8, 0x8D, 0xEA, 0x41)
    a.op(0xA9, 0xFF, 0x8D, 0xEB, 0x41)
    a.op(0x60)
    # start: X = entry*4 -> program start/end address and START
    a.label('start')
    for k, r in enumerate((0x02, 0x03, 0x04, 0x05)):
        a.abs_op(0xBD, 'table')                          # lda table,x   (+k patched below)
        a.op(0x8D, 0xE0 + r, 0x41)
        a.abs_fix[-1] = (a.abs_fix[-1][0], ('table', k))
    a.op(0xA9, 0x80, 0x8D, 0xE0, 0x41)                   # START
    a.op(0x60)
    # PLAY (called every frame)
    a.label('play')
    a.op(0xA5, V_MODE); a.br(0xD0, 'p_on'); a.op(0x60)   # single mode / finished: nothing
    a.label('p_on')
    if not no_apu:
        a.op(0xE6, V_FR, 0xA5, V_FR, 0x29, 0x0F); a.br(0xD0, 'p_f4a')   # inc fr ; lda fr ; and #$0F ; bne f4a
        a.op(0xA5, V_FR, 0x4A, 0x4A, 0x4A, 0x4A, 0x29, 0x03, 0xAA)     # note = (fr>>4)&3 -> X
        a.abs_op(0xBD, 'nlo'); a.op(0x8D, 0x02, 0x40)                    # $4002 = timer low
        a.abs_op(0xBD, 'nhi'); a.op(0x8D, 0x03, 0x40)                    # $4003 = timer high (restarts the note)
    a.label('p_f4a')
    a.op(0xAD, 0xEE, 0x41, 0x29, 0x08); a.br(0xF0, 'p_idle')   # lda $41EE ; and #8 ; beq idle
    a.op(0x60)                                           # still BUSY
    a.label('p_idle')
    a.op(0xA5, V_GAP, 0xC9, GAP_FRAMES); a.br(0xB0, 'p_next')  # lda gap ; cmp #GAP ; bcs next
    a.op(0xE6, V_GAP, 0x60)                              # inc gap ; rts
    a.label('p_next')
    a.op(0xA9, 0x00, 0x85, V_GAP, 0xE6, V_IDX, 0xA5, V_IDX, 0xC9, N); a.br(0x90, 'p_go')   # idx++ ; cmp #N ; bcc go
    a.op(0xA9, 0x00, 0x85, V_IDX, 0xE6, V_ROUND, 0xA5, V_ROUND, 0xC9, rounds); a.br(0x90, 'p_go')
    a.op(0xA9, 0x00, 0x85, V_MODE)                       # all rounds done
    if not no_apu: a.op(0x8D, 0x15, 0x40)                # APU off
    a.op(0x60)
    a.label('p_go')
    a.op(0xA5, V_IDX, 0x0A, 0x0A, 0xAA); a.abs_op(0x20, 'start'); a.op(0x60)

    a.label('nlo'); a.op(0xAB, 0x52, 0x1C, 0x52)          # C4 E4 G4 E4 (timer low)
    a.label('nhi'); a.op(0x01, 0x01, 0x01, 0x01)          # timer high (0x1AB 0x152 0x11C 0x152)
    # patch ('table', k) fixups: table + k
    fixes = []
    for pos, t in a.abs_fix:
        fixes.append((pos, t))
    a.abs_fix = []
    code_len = len(a.b)
    table_addr = LOAD + code_len
    for pos, t in fixes:
        if isinstance(t, tuple):
            struct.pack_into('<H', a.b, pos, table_addr + t[1])
        else:
            a.abs_fix.append((pos, t))
    code = a.done(table_addr)
    play = LOAD + a.labels['play']
    for s, e in entries:
        code += struct.pack('<HH', s, e)

    hdr = bytearray(128)
    hdr[0:5] = b'NESM\x1a'
    hdr[5] = 1; hdr[6] = N + 1; hdr[7] = 1
    struct.pack_into('<HHH', hdr, 8, LOAD, LOAD + a.labels['init'], play)
    def put(off, text):
        hdr[off:off + 32] = text.encode('ascii')[:31].ljust(32, b'\0')
    put(0x0E, 'F4A PVI test'); put(0x2E, 'nsfplay_F4A tools'); put(0x4E, 'test file')
    struct.pack_into('<H', hdr, 0x6E, 16639)             # NTSC speed
    struct.pack_into('<H', hdr, 0x78, 19997)             # PAL speed
    open(sys.argv[2], 'wb').write(bytes(hdr) + bytes(code))
    print('%s: %d songs (1 = demo x%d, 2..%d = single), %d bytes' % (sys.argv[2], N + 1, rounds, N + 1, 128 + len(code)))

main()
