// f4a_bus_test: check that F4A is reachable through the NSF player's CPU bus.
//
//   f4a_bus_test <file.nsf> <file.pvi> [out_prefix]
//
// Loads a real NSF, supplies the PVI data part as F4A data, then (from outside the
// emulated CPU) writes $41E0-$41EF through player.stack, exactly the bus path the
// 6502 uses, and renders. Checks:
//   1. with F4A data: status ($41EE) is readable, BUSY while playing, EOS at the end
//   2. without F4A data: $41EE is not claimed by anything (F4A is off)
//   3. the output with F4A playing differs from the output without it
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <string>
#include "xgm/xgm.h"
#include "xgm/player/nsf/nsfplay.h"
#include "xgm/player/nsf/nsfconfig.h"

using namespace xgm;

static std::vector<uint8_t> slurp(const char *p)
{
  std::vector<uint8_t> b; FILE *f = fopen(p, "rb"); if (!f) return b;
  uint8_t t[4096]; size_t n; while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n);
  fclose(f); return b;
}

static int run(const char *nsfpath, const std::vector<uint8_t> *pvi, std::vector<int16_t> &pcm, bool play, unsigned &st_busy, unsigned &st_end, bool &claimed)
{
  NSF nsf; NSFPlayerConfig config; NSFPlayer player;
  if (!nsf.LoadFile(nsfpath)) { fprintf(stderr, "NSF load: %s\n", nsf.LoadError()); return 1; }
  nsf.SetDefaults(60000, 0, 1);
  config["APU2_OPTION5"] = 0; config["APU2_OPTION7"] = 0;
  player.SetConfig(&config);
  if (pvi)
  {
    unsigned off = (*pvi)[6] | ((*pvi)[7] << 8);
    if (!player.SetF4AData(pvi->data() + off, (UINT32)(pvi->size() - off))) { fprintf(stderr, "SetF4AData failed\n"); return 1; }
  }
  if (!player.Load(&nsf)) { fprintf(stderr, "player load\n"); return 1; }
  player.SetPlayFreq(44100); player.SetChannels(1); player.SetSong(0); player.Reset();

  UINT32 v = 0; claimed = player.stack.Read(0x41EE, v);
  auto W = [&](unsigned r, unsigned val) { player.stack.Write(0x41E0 + r, val); };
  if (play)
  {
    // 808.PVI table entry 0 = start 0000, end 003A
    W(0x01, 0xC0); W(0x02, 0); W(0x03, 0); W(0x04, 0x3A); W(0x05, 0); W(0x09, 0xBA); W(0x0A, 0x49); W(0x0B, 255); W(0x00, 0x80);
  }
  st_busy = 0; st_end = 0;
  int16_t buf[4410];
  for (int blk = 0; blk < 100; blk++)       // 10 s
  {
    player.Render(buf, 4410);
    pcm.insert(pcm.end(), buf, buf + 4410);
    UINT32 s = 0;
    if (player.stack.Read(0x41EE, s)) { if (blk == 0) st_busy = s; st_end = s; }
  }
  return 0;
}

int main(int argc, char **argv)
{
  if (argc < 3) { fprintf(stderr, "usage: %s file.nsf file.pvi\n", argv[0]); return 2; }
  std::vector<uint8_t> pvi = slurp(argv[2]);
  if (pvi.size() < 0x210) { fprintf(stderr, "bad pvi\n"); return 1; }
  std::vector<int16_t> a, b, c; unsigned sb, se, sb2, se2, sb3, se3; bool c1, c2, c3;
  if (run(argv[1], &pvi, a, true, sb, se, c1)) return 1;     // F4A on, playing
  if (run(argv[1], &pvi, b, false, sb2, se2, c2)) return 1;  // F4A on, idle
  if (run(argv[1], NULL, c, false, sb3, se3, c3)) return 1;  // F4A off
  size_t diff_ab = 0, diff_bc = 0;
  for (size_t i = 0; i < a.size(); i++) if (a[i] != b[i]) diff_ab++;
  for (size_t i = 0; i < b.size(); i++) if (b[i] != c[i]) diff_bc++;
  printf("F4A on, playing : $41EE claimed=%d, status after 100ms=%02X, at end=%02X\n", c1, sb, se);
  printf("F4A on, idle    : $41EE claimed=%d\n", c2);
  printf("F4A off         : $41EE claimed=%d\n", c3);
  printf("samples differing: playing vs idle = %zu / %zu ; idle vs F4A-off = %zu\n", diff_ab, a.size(), diff_bc);
  bool ok = c1 && c2 && !c3 && (sb & 8) && (se & 1) && !(se & 8) && diff_ab > 0 && diff_bc == 0;
  printf("%s\n", ok ? "PASS" : "FAIL");
  return ok ? 0 : 1;
}
