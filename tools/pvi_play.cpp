// pvi_play: play every sample of a PC-98 .PVI file through the F4A device model
// (nsfplay/xgm/devices/Sound/nes_f4a.cpp) by writing its registers $41E0-$41EF
// the way an NSF program would, and write one WAV per sample.
//
//   pvi_play <file.pvi> <outdir> [delta_n]
//
// delta_n defaults to the value in PVI header bytes 08-09 (0x49BA = 16 kHz).
// The WAV is written at the F4A tick rate (8 MHz / 144 = 55555.6 Hz, rounded).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <vector>
#include <string>
#include "devices/Sound/nes_f4a.h"

using namespace xgm;

static void put16(FILE *f, unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); }
static void put32(FILE *f, unsigned v) { put16(f, v & 0xFFFF); put16(f, v >> 16); }

static bool write_wav(const std::string &path, const std::vector<int16_t> &pcm, unsigned rate)
{
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) return false;
  unsigned bytes = (unsigned)pcm.size() * 2;
  fwrite("RIFF", 1, 4, f); put32(f, 36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
  put32(f, 16); put16(f, 1); put16(f, 1); put32(f, rate); put32(f, rate * 2); put16(f, 2); put16(f, 16);
  fwrite("data", 1, 4, f); put32(f, bytes);
  fwrite(pcm.data(), 2, pcm.size(), f);
  fclose(f);
  return true;
}

int main(int argc, char **argv)
{
  if (argc < 3) { fprintf(stderr, "usage: %s file.pvi outdir [delta_n]\n", argv[0]); return 2; }
  FILE *f = fopen(argv[1], "rb");
  if (!f) { perror(argv[1]); return 1; }
  std::vector<uint8_t> b;
  { uint8_t tmp[4096]; size_t n; while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) b.insert(b.end(), tmp, tmp + n); }
  fclose(f);
  if (b.size() < 0x210 || memcmp(b.data(), "PVI2", 4) != 0) { fprintf(stderr, "not a PVI2 file\n"); return 1; }

  unsigned data_off = b[6] | (b[7] << 8);                 // 0x0210
  unsigned hdr_delta = b[8] | (b[9] << 8);                // 0x49BA
  unsigned delta = (argc > 3) ? (unsigned)strtoul(argv[3], 0, 0) : hdr_delta;
  if (data_off > b.size()) { fprintf(stderr, "bad data offset\n"); return 1; }
  printf("%s: size %zu, data offset 0x%X, header delta-N 0x%04X, using 0x%04X (%.1f Hz)\n",
         argv[1], b.size(), data_off, hdr_delta, delta, delta * NES_F4A::OPNA_RATE / 65536.0);

  NES_F4A f4a;
  f4a.SetData(b.data() + data_off, (UINT32)(b.size() - data_off));

  const unsigned rate = 55556;
  std::string base = argv[1];
  size_t sl = base.find_last_of("/\\"); if (sl != std::string::npos) base = base.substr(sl + 1);
  size_t dot = base.find_last_of('.'); if (dot != std::string::npos) base = base.substr(0, dot);

  for (int i = 0; i < 128; i++)
  {
    unsigned s = b[0x10 + 4 * i] | (b[0x11 + 4 * i] << 8);
    unsigned e = b[0x12 + 4 * i] | (b[0x13 + 4 * i] << 8);
    if (e == 0) continue;

    f4a.Reset();
    auto W = [&](unsigned r, unsigned v) { f4a.Write(0x41E0 + r, v); };
    W(0x01, 0xC0);                       // L+R
    W(0x02, s & 255);  W(0x03, s >> 8);  // start (32-byte units)
    W(0x04, e & 255);  W(0x05, e >> 8);  // end   (32-byte units)
    W(0x09, delta & 255); W(0x0A, delta >> 8);
    W(0x0B, 255);                        // level
    W(0x00, 0x80);                       // START, no REPEAT

    std::vector<int16_t> pcm;
    long max_ticks = 55556L * 20;        // safety: 20 s
    bool saw_busy = false;
    unsigned long ticks = 0;
    while (ticks < (unsigned long)max_ticks)
    {
      f4a.Step(); ticks++;
      UINT32 st = 0; f4a.Read(0x41EE, st);
      if (st & 0x08) saw_busy = true;
      INT32 o[2]; f4a.Render(o);
      // Render applies the provisional MASTER (0.09) and the stereo mix; undo that for listening
      INT32 v = (o[0] * 256) / 23;
      if (v > 32767) v = 32767; if (v < -32768) v = -32768;
      pcm.push_back((int16_t)v);
      if (saw_busy && !(st & 0x08)) break;
    }
    UINT32 st = 0; f4a.Read(0x41EE, st);
    char name[512]; snprintf(name, sizeof name, "%s/%s_%03d.wav", argv[2], base.c_str(), i);
    write_wav(name, pcm, rate);
    int peak = 0; for (int16_t v : pcm) peak = std::max(peak, (int)std::abs((int)v));
    unsigned bytes = (e + 1 - s) * 32;
    printf("  #%3d start %04X end %04X: %5u bytes -> %6lu ticks (%.3f s; nibbles/Delta-N expect %.3f s), peak %5d, status %02X (EOS=%d)\n",
           i, s, e, bytes, ticks, ticks / (double)rate, (bytes * 2 - 3) / (delta * NES_F4A::OPNA_RATE / 65536.0),
           peak, st, st & 1);
  }
  return 0;
}
