// pvi_make: WAV / MP3 files -> one PVI file (F4A / PC-98 ADPCM bank).
//
//   pvi_make -o out.pvi [options] a.wav b.wav ...
//     -r HZ          target sample rate (default 16000). The real rate is Delta-N * 8MHz/144 / 65536.
//     --delta N      give Delta-N directly (overrides -r)
//     --gain DB      gain applied to every sample (default 0)
//     --normalize [DB]   scale each sample so its peak is DB dBFS (default -1)
//     --preview DIR  also write what the chip will play (decoded) as DIR/NNN.wav
// Input order = table order (entry 0, 1, ...). Max 128 samples.
#include <cstdlib>
#include "pvilib.h"

static std::string base_name(const std::string &p)
{
  size_t s = p.find_last_of("/\\"); std::string b = (s == std::string::npos) ? p : p.substr(s + 1);
  size_t d = b.find_last_of('.'); return d == std::string::npos ? b : b.substr(0, d);
}

int main(int argc, char **argv)
{
  std::string outp, preview; double rate = 16000, gain_db = 0, norm_db = -1; bool norm = false; long delta_arg = -1;
  std::vector<std::string> in;
  for (int i = 1; i < argc; i++)
  {
    std::string a = argv[i];
    auto need = [&]() -> const char * { if (i + 1 >= argc) { fprintf(stderr, "%s needs a value\n", a.c_str()); exit(2); } return argv[++i]; };
    if (a == "-o") outp = need();
    else if (a == "-r") rate = atof(need());
    else if (a == "--delta") delta_arg = strtol(need(), 0, 0);
    else if (a == "--gain") gain_db = atof(need());
    else if (a == "--normalize")
    {
      norm = true;
      if (i + 1 < argc) { char *end = 0; double v = strtod(argv[i + 1], &end); if (end != argv[i + 1] && *end == 0) { norm_db = v; i++; } }
    }
    else if (a == "--preview") preview = need();
    else if (a.size() > 1 && a[0] == '-') { fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
    else in.push_back(a);
  }
  if (outp.empty() || in.empty()) { fprintf(stderr, "usage: %s -o out.pvi [-r HZ | --delta N] [--gain DB] [--normalize [DB]] [--preview DIR] a.wav b.mp3 ...\n", argv[0]); return 2; }
  unsigned delta = delta_arg >= 0 ? (unsigned)delta_arg : pvi::delta_n_for(rate);
  if (delta < 1 || delta > 0xFFFF) { fprintf(stderr, "Delta-N out of range\n"); return 2; }
  double real = pvi::rate_of(delta);
  printf("Delta-N 0x%04X = %.1f Hz (%zu input files)\n", delta, real, in.size());

  std::vector<pvi::Bytes> blobs;
  for (size_t k = 0; k < in.size(); k++)
  {
    pvi::Audio au; std::string err;
    if (!pvi::read_audio(in[k], au, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
    pvi::Settings st; st.delta = delta; st.gain_db = gain_db; st.normalize = norm; st.norm_db = norm_db;
    pvi::Converted cv = pvi::convert(au, st);
    pvi::Bytes &enc = cv.enc;
    printf("  #%3zu %-24s %5.1f kHz %7zu -> %7zu samples, %4zu units, peak %5.0f, SNR %5.1f dB%s\n", k, base_name(in[k]).c_str(),
           au.rate / 1000.0, au.s.size(), cv.target.size(), cv.units, cv.peak, cv.snr, cv.clipped ? "  (CLIPPED)" : "");
    if (!preview.empty())
    {
      char nm[64]; snprintf(nm, sizeof nm, "/%03zu.wav", k);
      std::vector<int16_t> pl(cv.decoded.begin(), cv.decoded.begin() + std::min(cv.decoded.size(), cv.target.size()));
      pvi::write_wav16(preview + nm, pl, (unsigned)std::lrint(real));
    }
    blobs.push_back(enc);
  }
  pvi::Bytes file; std::vector<pvi::Entry> ent; std::string err;
  if (!pvi::build(blobs, delta, file, ent, err)) { fprintf(stderr, "%s\n", err.c_str()); return 1; }
  FILE *f = fopen(outp.c_str(), "wb"); if (!f) { perror(outp.c_str()); return 1; }
  fwrite(file.data(), 1, file.size(), f); fclose(f);
  printf("%s: %zu bytes, %zu entries, last end unit 0x%04X\n", outp.c_str(), file.size(), ent.size(), ent.back().end);
  return 0;
}
