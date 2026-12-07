// nsfp_pack: build an NSFP container from an NSF (and optionally a PVI).
//
//   nsfp_pack out.nsfp in.nsf [in.pvi] [--manifest text] [--extra-ignorable] [--extra-critical] [--bad-crc]
//
// The last three only exist to make test files for the reader (unknown ignorable chunk,
// unknown critical chunk, wrong CRC).
#include <cstdio>
#include <cstdlib>
#include <string>
#include "../nsfplay/contrib/nsfp.h"

static bool slurp(const char *p, nsfp::Bytes &b)
{
  FILE *f = fopen(p, "rb"); if (!f) { perror(p); return false; }
  uint8_t t[4096]; size_t n; while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n);
  fclose(f); return true;
}

int main(int argc, char **argv)
{
  if (argc < 3) { fprintf(stderr, "usage: %s out.nsfp in.nsf [in.pvi] [--manifest text] [--extra-ignorable] [--extra-critical] [--bad-crc]\n", argv[0]); return 2; }
  std::vector<nsfp::Chunk> chunks;
  nsfp::Chunk nsf = {{'N','S','F',' '}, nsfp::FLAG_CRITICAL, {}};
  if (!slurp(argv[2], nsf.payload)) return 1;
  chunks.push_back(nsf);
  bool bad_crc = false;
  std::string manifest, pvi_path;
  bool extra_ign = false, extra_crit = false;
  for (int i = 3; i < argc; i++)
  {
    std::string a = argv[i];
    if (a == "--manifest" && i + 1 < argc) manifest = argv[++i];
    else if (a == "--extra-ignorable") extra_ign = true;
    else if (a == "--extra-critical") extra_crit = true;
    else if (a == "--bad-crc") bad_crc = true;
    else if (pvi_path.empty()) pvi_path = a;
    else { fprintf(stderr, "unexpected argument %s\n", a.c_str()); return 2; }
  }
  if (!pvi_path.empty())
  {
    nsfp::Chunk f4a = {{'F','4','A',' '}, nsfp::FLAG_CRITICAL, {}};
    if (!slurp(pvi_path.c_str(), f4a.payload)) return 1;
    size_t off; std::string err;
    if (!nsfp::pvi_data_area(f4a.payload, off, err)) { fprintf(stderr, "%s: %s\n", pvi_path.c_str(), err.c_str()); return 1; }
    chunks.push_back(f4a);
  }
  if (!manifest.empty()) { nsfp::Chunk m = {{'M','N','F','T'}, 0, nsfp::Bytes(manifest.begin(), manifest.end())}; chunks.push_back(m); }
  if (extra_ign) { nsfp::Chunk x = {{'X','T','S','T'}, 0, nsfp::Bytes(10, 0x55)}; chunks.push_back(x); }
  if (extra_crit) { nsfp::Chunk x = {{'X','C','R','T'}, nsfp::FLAG_CRITICAL, nsfp::Bytes(10, 0x55)}; chunks.push_back(x); }
  nsfp::Bytes out = nsfp::build(chunks);
  if (bad_crc) out[nsfp::BLOCK + 12] ^= 1;   // first chunk's CRC field
  FILE *f = fopen(argv[1], "wb"); if (!f) { perror(argv[1]); return 1; }
  fwrite(out.data(), 1, out.size(), f); fclose(f);
  printf("%s: %zu bytes, %zu chunks\n", argv[1], out.size(), chunks.size());
  return 0;
}
