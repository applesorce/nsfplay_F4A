// level_probe: output level (peak / RMS) of each sound chip of an NSF, one chip at a time
// (MASK mutes all the others), measured on the real nsf2wav-style output path.
//   level_probe <file.nsf> [track] [seconds] [file.pvi]
// MASK bits: APU 0-1, DMC 2-4, FDS 5, MMC5 6-8, 5B 9-11, VRC6 12-14, VRC7 15-20, N163 21-28, F4A 29
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <vector>
#include "xgm/xgm.h"
#include "xgm/player/nsf/nsfplay.h"
#include "xgm/player/nsf/nsfconfig.h"
using namespace xgm;

struct Dev { const char *name; int lo, n; };
int main(int argc, char **argv)
{
  if (argc < 2) return 2;
  int track = argc > 2 ? atoi(argv[2]) : 1;
  int secs = argc > 3 ? atoi(argv[3]) : 20;
  std::vector<uint8_t> pvi;
  if (argc > 4) { FILE *f = fopen(argv[4], "rb"); uint8_t t[4096]; size_t n; while ((n = fread(t, 1, 4096, f)) > 0) pvi.insert(pvi.end(), t, t + n); fclose(f); }
  Dev devs[] = {{"APU",0,2},{"DMC",2,3},{"FDS",5,1},{"MMC5",6,3},{"5B",9,3},{"VRC6",12,3},{"VRC7",15,6},{"N163",21,8},{"F4A",29,1}};
  for (Dev &d : devs)
  {
    int all = 0; for (Dev &e : devs) all |= ((1 << e.n) - 1) << e.lo;
    int keep = ((1 << d.n) - 1) << d.lo;
    NSF nsf; NSFPlayerConfig config; NSFPlayer player;
    if (!nsf.LoadFile(argv[1])) { fprintf(stderr, "load\n"); return 1; }
    nsf.SetDefaults(secs * 1000, 0, 1);
    config["APU2_OPTION5"] = 0; config["APU2_OPTION7"] = 0; config["MASTER_VOLUME"] = 256;
    config["MASK"] = all & ~keep;
    player.SetConfig(&config);
    if (!pvi.empty()) { unsigned off = pvi[6] | (pvi[7] << 8); player.SetF4AData(pvi.data() + off, (UINT32)(pvi.size() - off)); }
    player.Load(&nsf); player.SetPlayFreq(48000); player.SetChannels(1); player.SetSong(track - 1); player.Reset();
    int16_t buf[4800]; double s2 = 0; long n = 0; int pk = 0;
    for (int i = 0; i < secs * 10; i++) { player.Render(buf, 4800); for (int k = 0; k < 4800; k++) { int v = abs(buf[k]); if (v > pk) pk = v; s2 += (double)buf[k] * buf[k]; n++; } }
    if (pk > 0) printf("  %-5s peak %6d  rms %7.1f\n", d.name, pk, sqrt(s2 / n));
  }
  return 0;
}
