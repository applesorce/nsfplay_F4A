// NSFP container reader/writer (header-only). Format: see doc/NSFP_FORMAT.md.
//
//   file header block (256 bytes): "NSFP", version u16 (=1), reserved u16, chunk count u32, reserved u32, zero fill
//   per chunk: chunk header block (256 bytes): type[4], flags u32 (bit0 = critical), payload size u32, CRC32 u32, zero fill
//              + payload, zero-padded to a multiple of 256 bytes
//   all little-endian.
#ifndef NSFP_H_
#define NSFP_H_

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace nsfp
{
  typedef std::vector<uint8_t> Bytes;

  static const uint32_t BLOCK = 256;
  static const uint16_t VERSION = 1;
  static const uint32_t FLAG_CRITICAL = 1;
  static const uint32_t F4A_DATA_MAX = 0x200000; // 2MB, same as NSFPlayer::F4A_DATA_MAX

  inline uint32_t crc32(const uint8_t *p, size_t n)
  {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++)
    {
      c ^= p[i];
      for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
  }

  inline uint32_t rd32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
  inline uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
  inline void wr32(Bytes &b, uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((v >> (8 * i)) & 255); }
  inline void wr16(Bytes &b, uint16_t v) { b.push_back(v & 255); b.push_back(v >> 8); }
  inline void pad_to_block(Bytes &b) { while (b.size() % BLOCK) b.push_back(0); }

  inline bool is_nsfp(const uint8_t *p, size_t n) { return n >= 4 && memcmp(p, "NSFP", 4) == 0; }

  struct Chunk
  {
    char type[4];
    uint32_t flags;
    Bytes payload;
  };

  // ---- writer ----
  inline void append_chunk(Bytes &out, const char type[4], uint32_t flags, const Bytes &payload)
  {
    out.insert(out.end(), type, type + 4);
    wr32(out, flags);
    wr32(out, (uint32_t)payload.size());
    wr32(out, crc32(payload.data(), payload.size()));
    pad_to_block(out);
    out.insert(out.end(), payload.begin(), payload.end());
    pad_to_block(out);
  }

  inline Bytes build(const std::vector<Chunk> &chunks)
  {
    Bytes out;
    out.insert(out.end(), {'N', 'S', 'F', 'P'});
    wr16(out, VERSION);
    wr16(out, 0);
    wr32(out, (uint32_t)chunks.size());
    wr32(out, 0);
    pad_to_block(out);
    for (const Chunk &c : chunks) append_chunk(out, c.type, c.flags, c.payload);
    return out;
  }

  // ---- reader ----
  struct Parsed
  {
    Bytes nsf;     // "NSF " chunk (required)
    Bytes f4a;     // "F4A " chunk = the PVI file as is (optional)
    bool has_f4a = false;
    std::string manifest; // "MNFT" chunk text (optional, not interpreted)
  };

  // Returns true on success; on failure err says why.
  inline bool parse(const uint8_t *p, size_t n, Parsed &out, std::string &err)
  {
    if (n < BLOCK || !is_nsfp(p, n)) { err = "not an NSFP file"; return false; }
    uint16_t ver = rd16(p + 4);
    if (ver != VERSION) { err = "unsupported NSFP version " + std::to_string(ver); return false; }
    uint32_t count = rd32(p + 8);
    size_t pos = BLOCK;
    bool have_nsf = false;
    for (uint32_t i = 0; i < count; i++)
    {
      if (n - pos < BLOCK || pos > n) { err = "truncated chunk header"; return false; }
      const uint8_t *h = p + pos;
      char type[5]; memcpy(type, h, 4); type[4] = 0;
      uint32_t flags = rd32(h + 4), size = rd32(h + 8), crc = rd32(h + 12);
      pos += BLOCK;
      uint64_t padded = ((uint64_t)size + BLOCK - 1) / BLOCK * BLOCK;
      if (padded > n - pos) { err = std::string("truncated payload of chunk '") + type + "'"; return false; }
      const uint8_t *d = p + pos;
      pos += (size_t)padded;
      if (crc32(d, size) != crc) { err = std::string("CRC mismatch in chunk '") + type + "'"; return false; }
      if (!memcmp(type, "NSF ", 4))
      {
        if (have_nsf) { err = "duplicate NSF chunk"; return false; }
        out.nsf.assign(d, d + size); have_nsf = true;
      }
      else if (!memcmp(type, "F4A ", 4))
      {
        if (out.has_f4a) { err = "duplicate F4A chunk"; return false; }
        out.f4a.assign(d, d + size); out.has_f4a = true;
      }
      else if (!memcmp(type, "MNFT", 4))
      {
        out.manifest.assign((const char *)d, size);
      }
      else if (flags & FLAG_CRITICAL)
      {
        err = std::string("unknown critical chunk '") + type + "'"; return false;
      }
      // unknown ignorable chunk: skipped
    }
    if (!have_nsf) { err = "no NSF chunk"; return false; }
    return true;
  }

  // ---- PVI (PC-98 ADPCM bank, "PVI2") ----
  // The data part starts at the offset in bytes 06-07 (0x0210 in the sample files) and is placed at F4A address 0.
  inline bool pvi_data_area(const Bytes &pvi, size_t &off, std::string &err)
  {
    if (pvi.size() < 0x210 || memcmp(pvi.data(), "PVI2", 4) != 0) { err = "not a PVI2 file"; return false; }
    off = rd16(pvi.data() + 6);
    if (off < 0x10 || off > pvi.size()) { err = "bad PVI data offset"; return false; }
    if (pvi.size() - off > F4A_DATA_MAX) { err = "PVI data larger than 2MB"; return false; }
    return true;
  }
}

#endif
