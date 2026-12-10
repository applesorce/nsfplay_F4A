// pvilib.h: building blocks of the PVI tool (header-only, no GUI dependencies).
//   WAV / MP3 reading -> mono float, sample-rate conversion, ADPCM-B encode/decode (F4A/YM2608 rules),
//   PVI file builder.  The GUI will use the same functions.
#ifndef PVILIB_H_
#define PVILIB_H_

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// MP3 decoding: minimp3 (CC0), tools/third_party/minimp3. The buffer API only; no file I/O from the library.
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_STDIO
#include "../third_party/minimp3/minimp3_ex.h"

namespace pvi
{
  typedef std::vector<uint8_t> Bytes;

  // F4A / YM2608 sample tick: 8 MHz / 144
  static const double OPNA_RATE = 8000000.0 / 144.0;

  struct Audio { std::vector<float> s; double rate = 0; };   // mono, -1..1

  // ---------- WAV ----------
  inline uint32_t le32(const uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
  inline uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

  // PCM 8/16/24/32 bit and float32/64, any channel count (mixed down to mono by averaging).
  inline bool read_wav(const std::string &path, Audio &out, std::string &err)
  {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) { err = "cannot open " + path; return false; }
    Bytes b; uint8_t t[8192]; size_t n;
    while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n);
    fclose(f);
    if (b.size() < 12 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) { err = path + ": not a RIFF/WAVE file"; return false; }
    size_t pos = 12; int fmt = 0, ch = 0, bits = 0; uint32_t rate = 0; const uint8_t *data = 0; size_t dlen = 0;
    while (pos + 8 <= b.size())
    {
      uint32_t sz = le32(&b[pos + 4]); size_t body = pos + 8;
      size_t avail = std::min<size_t>(sz, b.size() - body);
      if (!memcmp(&b[pos], "fmt ", 4) && avail >= 16)
      {
        fmt = le16(&b[body]); ch = le16(&b[body + 2]); rate = le32(&b[body + 4]); bits = le16(&b[body + 14]);
        if (fmt == 0xFFFE && avail >= 26) fmt = le16(&b[body + 24]);   // WAVE_FORMAT_EXTENSIBLE sub format
      }
      else if (!memcmp(&b[pos], "data", 4)) { data = &b[body]; dlen = avail; }
      pos = body + sz + (sz & 1);
    }
    if (!ch || !data) { err = path + ": no fmt/data chunk"; return false; }
    int bytes = bits / 8;
    bool isfloat = (fmt == 3);
    if (!((fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (isfloat && (bits == 32 || bits == 64)))) { err = path + ": unsupported WAV format"; return false; }
    size_t frames = dlen / (size_t)(bytes * ch);
    out.rate = rate; out.s.assign(frames, 0.f);
    for (size_t i = 0; i < frames; i++)
    {
      double acc = 0;
      for (int c = 0; c < ch; c++)
      {
        const uint8_t *p = data + (i * ch + c) * bytes; double v;
        if (isfloat) { if (bits == 32) { float x; memcpy(&x, p, 4); v = x; } else { double x; memcpy(&x, p, 8); v = x; } }
        else if (bits == 8) v = (p[0] - 128) / 128.0;
        else if (bits == 16) v = (int16_t)le16(p) / 32768.0;
        else if (bits == 24) v = (int32_t)((p[0] << 8) | (p[1] << 16) | ((uint32_t)p[2] << 24)) / 2147483648.0;
        else v = (int32_t)le32(p) / 2147483648.0;
        acc += v;
      }
      out.s[i] = (float)(acc / ch);
    }
    return true;
  }

  // MP3 (MPEG-1/2/2.5 Layer III, any channel count; mixed down to mono by averaging).
  inline bool read_mp3(const std::string &path, Audio &out, std::string &err)
  {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) { err = "cannot open " + path; return false; }
    Bytes b; uint8_t t[8192]; size_t n;
    while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n);
    fclose(f);
    static mp3dec_t dec;   // large; keep it off the stack
    mp3dec_file_info_t info; memset(&info, 0, sizeof info);
    int r = mp3dec_load_buf(&dec, b.data(), b.size(), &info, NULL, NULL);
    if (r || !info.buffer || !info.samples || info.channels < 1 || info.hz < 1)
    { free(info.buffer); err = path + ": cannot decode as MP3"; return false; }
    size_t frames = info.samples / (size_t)info.channels;
    out.rate = info.hz; out.s.assign(frames, 0.f);
    for (size_t i = 0; i < frames; i++)
    {
      double acc = 0;
      for (int c = 0; c < info.channels; c++) acc += info.buffer[i * info.channels + c] / 32768.0;
      out.s[i] = (float)(acc / info.channels);
    }
    free(info.buffer);
    return true;
  }

  // Picks the reader from the file extension (.mp3 -> MP3, anything else -> WAV).
  inline bool read_audio(const std::string &path, Audio &out, std::string &err)
  {
    size_t d = path.find_last_of('.');
    std::string e = d == std::string::npos ? "" : path.substr(d);
    for (char &c : e) c = (char)tolower((unsigned char)c);
    return e == ".mp3" ? read_mp3(path, out, err) : read_wav(path, out, err);
  }

  inline bool write_wav16(const std::string &path, const std::vector<int16_t> &pcm, unsigned rate)
  {
    FILE *f = fopen(path.c_str(), "wb"); if (!f) return false;
    auto p16 = [&](unsigned v) { fputc(v & 255, f); fputc((v >> 8) & 255, f); };
    auto p32 = [&](unsigned v) { p16(v & 0xFFFF); p16(v >> 16); };
    unsigned bytes = (unsigned)pcm.size() * 2;
    fwrite("RIFF", 1, 4, f); p32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
    p32(16); p16(1); p16(1); p32(rate); p32(rate * 2); p16(2); p16(16);
    fwrite("data", 1, 4, f); p32(bytes); fwrite(pcm.data(), 2, pcm.size(), f);
    fclose(f); return true;
  }

  // ---------- sample-rate conversion (windowed sinc, anti-aliased when going down) ----------
  inline std::vector<float> resample(const std::vector<float> &x, double src, double dst)
  {
    if (x.empty()) return x;
    if (std::fabs(src - dst) < 1e-9) return x;
    const double PI = 3.14159265358979323846;
    double scale = std::min(1.0, dst / src);          // cutoff relative to the source Nyquist
    double half = 16.0 / scale;                        // 16 zero crossings of the low-pass
    size_t nout = (size_t)std::floor((double)x.size() * dst / src);
    std::vector<float> y(nout);
    for (size_t j = 0; j < nout; j++)
    {
      double t = (double)j * src / dst;
      long i0 = (long)std::ceil(t - half), i1 = (long)std::floor(t + half);
      double acc = 0;
      for (long i = i0; i <= i1; i++)
      {
        if (i < 0 || i >= (long)x.size()) continue;
        double d = (double)i - t, a = d * scale;
        double sinc = (std::fabs(a) < 1e-12) ? 1.0 : std::sin(PI * a) / (PI * a);
        double w = d / half; double win = 0.42 + 0.5 * std::cos(PI * w) + 0.08 * std::cos(2 * PI * w);   // Blackman
        acc += x[i] * scale * sinc * win;
      }
      y[j] = (float)acc;
    }
    return y;
  }

  // ---------- ADPCM-B (same arithmetic as the F4A decoder) ----------
  struct Dec
  {
    int accum = 0, step = 127;
    int feed(unsigned d)   // d = 4-bit code; returns the new output sample
    {
      static const int scale[8] = {57, 57, 57, 57, 77, 102, 128, 153};
      int delta = (2 * (d & 7) + 1) * step / 8;
      if (d & 8) delta = -delta;
      accum = std::min(32767, std::max(-32768, accum + delta));
      step = std::min(24576, std::max(127, step * scale[d & 7] / 64));
      return accum;
    }
  };

  // Encodes the target samples (-32768..32767). For each sample the code (of 16) that leaves the
  // decoder closest to the target is chosen (closed loop).  The result is padded with silence
  // targets so that (a) the last 3 nibbles, which the chip does not play, carry only silence, and
  // (b) the size is a whole number of 32-byte units.  Returns the number of 32-byte units.
  inline size_t encode(const std::vector<int> &target, Bytes &out)
  {
    size_t n = target.size() + 3;                       // + the 3 nibbles that are never played
    size_t units = std::max<size_t>(1, (n + 63) / 64);  // 64 nibbles per 32-byte unit
    size_t total = units * 64;
    Dec d; uint8_t cur = 0;
    for (size_t i = 0; i < total; i++)
    {
      int tg = (i < target.size()) ? target[i] : 0;
      unsigned best = 0; int besterr = 1 << 30;
      for (unsigned c = 0; c < 16; c++)
      {
        Dec t = d; int v = t.feed(c); int e = std::abs(v - tg);
        if (e < besterr) { besterr = e; best = c; }
      }
      d.feed(best);
      if (i & 1) out.push_back((uint8_t)(cur | best)); else cur = (uint8_t)(best << 4);
    }
    return units;
  }

  inline std::vector<int16_t> decode(const uint8_t *p, size_t bytes)
  {
    std::vector<int16_t> o; Dec d;
    for (size_t i = 0; i < bytes; i++) { o.push_back((int16_t)d.feed(p[i] >> 4)); o.push_back((int16_t)d.feed(p[i] & 15)); }
    return o;
  }


  inline uint16_t delta_n_for(double rate) { double v = std::floor(rate * 65536.0 / OPNA_RATE + 0.5); return (uint16_t)std::min(65535.0, std::max(1.0, v)); }
  inline double rate_of(unsigned delta) { return delta * OPNA_RATE / 65536.0; }

  // ---------- one sample: Audio -> ADPCM ----------
  struct Settings { double rate = 16000; long delta = -1; double gain_db = 0; bool normalize = false; double norm_db = -1; };
  struct Converted
  {
    Bytes enc; size_t units = 0; std::vector<int> target; std::vector<int16_t> decoded;  // decoded: what the chip plays
    double peak = 0, snr = 99; int clipped = 0;
  };
  inline unsigned delta_of(const Settings &s) { return s.delta >= 0 ? (unsigned)s.delta : delta_n_for(s.rate); }

  inline Converted convert(const Audio &au, const Settings &st)
  {
    Converted c; double real = rate_of(delta_of(st));
    std::vector<float> y = resample(au.s, au.rate, real);
    double g = std::pow(10.0, st.gain_db / 20.0);
    if (st.normalize)
    {
      double pk = 0; for (float v : y) pk = std::max(pk, (double)std::fabs(v));
      if (pk > 0) g *= std::pow(10.0, st.norm_db / 20.0) / pk;
    }
    c.target.resize(y.size());
    for (size_t i = 0; i < y.size(); i++)
    {
      double v = y[i] * g * 32767.0;
      if (v > 32767) { v = 32767; c.clipped++; } if (v < -32768) { v = -32768; c.clipped++; }
      c.target[i] = (int)std::lrint(v); c.peak = std::max(c.peak, std::fabs(v));
    }
    c.units = encode(c.target, c.enc);
    c.decoded = decode(c.enc.data(), c.enc.size());
    double es = 0, en = 0;
    for (size_t i = 0; i < c.target.size(); i++) { double d = c.decoded[i] - c.target[i]; es += (double)c.target[i] * c.target[i]; en += d * d; }
    c.snr = en > 0 ? 10 * std::log10(es / en) : 99.0;
    return c;
  }

  // ---------- PVI ----------
  struct Entry { uint16_t start, end; };   // 32-byte units from the start of the data part, end inclusive


  // header: "PVI2", u16 0x0010 (table), u16 0x0210 (data), u16 default Delta-N, 0x02 (unknown, as in
  // the sample files), count, zeros; table 128 x (start, end); data.
  inline bool build(const std::vector<Bytes> &sample_data, unsigned delta, Bytes &out, std::vector<Entry> &entries, std::string &err)
  {
    if (sample_data.empty() || sample_data.size() > 128) { err = "need 1..128 samples"; return false; }
    Bytes data; entries.clear();
    for (const Bytes &s : sample_data)
    {
      size_t units = s.size() / 32;
      size_t start = data.size() / 32;
      if (start + units > 0xFFFE) { err = "total data exceeds 0xFFFD units (2 MB)"; return false; }
      entries.push_back({(uint16_t)start, (uint16_t)(start + units - 1)});
      data.insert(data.end(), s.begin(), s.end());
    }
    out.assign(0x210, 0);
    memcpy(&out[0], "PVI2", 4);
    out[4] = 0x10; out[6] = 0x10; out[7] = 0x02;
    out[8] = delta & 255; out[9] = delta >> 8; out[10] = 2; out[11] = (uint8_t)sample_data.size();
    for (size_t i = 0; i < entries.size(); i++)
    {
      uint8_t *t = &out[0x10 + 4 * i];
      t[0] = entries[i].start & 255; t[1] = entries[i].start >> 8; t[2] = entries[i].end & 255; t[3] = entries[i].end >> 8;
    }
    out.insert(out.end(), data.begin(), data.end());
    return true;
  }
}

#endif
