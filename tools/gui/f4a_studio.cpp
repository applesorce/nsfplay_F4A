// F4A Studio: cross-platform GUI (SDL2 + OpenGL3 + Dear ImGui) for
//   - making a PVI (F4A ADPCM bank) from WAV files, with a selectable sampling rate
//   - packing NSF + PVI into an NSFP container
// Uses tools/pvitool/pvilib.h and nsfplay/contrib/nsfp.h.
#include <SDL.h>
#include <SDL_opengl.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_opengl3.h"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "../pvitool/pvilib.h"
#include "../../nsfplay/contrib/nsfp.h"

namespace fs = std::filesystem;

static bool g_ja = false;   // a Japanese font was loaded
#define TR(en, ja) (g_ja ? (ja) : (en))

// ---------------------------------------------------------------- helpers
static bool slurp(const std::string &p, nsfp::Bytes &b, std::string &err)
{
  FILE *f = fopen(p.c_str(), "rb"); if (!f) { err = "cannot open " + p; return false; }
  b.clear(); uint8_t t[4096]; size_t n; while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n);
  fclose(f); return true;
}
static bool spit(const std::string &p, const nsfp::Bytes &b, std::string &err)
{
  FILE *f = fopen(p.c_str(), "wb"); if (!f) { err = "cannot write " + p; return false; }
  bool ok = fwrite(b.data(), 1, b.size(), f) == b.size(); fclose(f);
  if (!ok) err = "write error " + p;
  return ok;
}
static std::string lower_ext(const std::string &p)
{
  std::string e = fs::path(p).extension().string();
  for (char &c : e) c = (char)tolower((unsigned char)c);
  return e;
}
static std::string base_name(const std::string &p) { return fs::path(p).stem().string(); }

// ---------------------------------------------------------------- file browser (modal)
struct Browser
{
  bool open_req = false;
  std::string title, dir, ext_filter;   // ext_filter: ".wav" or ".nsf;.nsfe" ...
  bool save = false; bool multi = false;
  char name[512] = "";
  std::vector<std::string> picked;      // result
  bool done = false;
  std::vector<std::pair<std::string, bool>> list;   // name, is_dir
  std::vector<bool> sel;

  void start(const char *t, const std::string &filter, bool for_save, bool allow_multi, const std::string &start_dir, const std::string &def_name = "")
  {
    title = t; ext_filter = filter; save = for_save; multi = allow_multi;
    dir = start_dir.empty() ? fs::current_path().string() : start_dir;
    snprintf(name, sizeof name, "%s", def_name.c_str());
    picked.clear(); done = false; open_req = true; refresh();
  }
  bool match(const std::string &n) const
  {
    if (ext_filter.empty()) return true;
    std::string e = lower_ext(n); size_t p = 0;
    while (p <= ext_filter.size())
    {
      size_t q = ext_filter.find(';', p); if (q == std::string::npos) q = ext_filter.size();
      if (ext_filter.substr(p, q - p) == e) return true;
      p = q + 1;
    }
    return false;
  }
  void refresh()
  {
    list.clear();
    std::error_code ec;
    for (auto &de : fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec))
    {
      std::string n = de.path().filename().string(); std::error_code e2;
      bool d = de.is_directory(e2);
      if (d || match(n)) list.push_back({n, d});
    }
    std::sort(list.begin(), list.end(), [](auto &a, auto &b) { if (a.second != b.second) return a.second > b.second; return a.first < b.first; });
    sel.assign(list.size(), false);
  }
  void go(const fs::path &p) { std::error_code ec; fs::path c = fs::weakly_canonical(p, ec); dir = (ec ? p : c).string(); refresh(); }

  // returns true once when finished (check picked; empty = cancelled)
  bool ui()
  {
    if (open_req) { ImGui::OpenPopup(title.c_str()); open_req = false; }
    bool finished = false;
    ImGui::SetNextWindowSize(ImVec2(680, 460), ImGuiCond_Appearing);
    if (ImGui::BeginPopupModal(title.c_str(), nullptr, ImGuiWindowFlags_NoSavedSettings))
    {
      if (ImGui::Button(TR("Up", "上へ"))) { go(fs::path(dir).parent_path()); }
      ImGui::SameLine();
      char buf[1024]; snprintf(buf, sizeof buf, "%s", dir.c_str());
      ImGui::SetNextItemWidth(-1);
      if (ImGui::InputText("##dir", buf, sizeof buf, ImGuiInputTextFlags_EnterReturnsTrue))
      { std::error_code ec; if (fs::is_directory(buf, ec)) go(buf); }
      ImGui::BeginChild("##list", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * (save ? 2.2f : 1.4f)), true);
      for (size_t i = 0; i < list.size(); i++)
      {
        std::string label = (list[i].second ? "[D] " : "    ") + list[i].first;
        if (ImGui::Selectable(label.c_str(), sel[i], ImGuiSelectableFlags_AllowDoubleClick))
        {
          if (list[i].second) { if (ImGui::IsMouseDoubleClicked(0)) { go(fs::path(dir) / list[i].first); break; } }
          else
          {
            if (!(multi && ImGui::GetIO().KeyCtrl)) std::fill(sel.begin(), sel.end(), false);
            sel[i] = !sel[i] || !multi ? true : false;
            if (save) snprintf(name, sizeof name, "%s", list[i].first.c_str());
            if (!multi && ImGui::IsMouseDoubleClicked(0) && !save)
            { picked.push_back((fs::path(dir) / list[i].first).string()); finished = true; }
          }
        }
      }
      ImGui::EndChild();
      if (save) { ImGui::SetNextItemWidth(-120); ImGui::InputText(TR("File name", "ファイル名"), name, sizeof name); }
      if (multi) ImGui::TextDisabled("%s", TR("Ctrl+click: select several", "Ctrl+クリックで複数選択"));
      if (ImGui::Button(save ? TR("Save", "保存") : TR("Open", "開く"), ImVec2(100, 0)))
      {
        if (save) { if (name[0]) { picked.push_back((fs::path(dir) / name).string()); finished = true; } }
        else { for (size_t i = 0; i < list.size(); i++) if (sel[i] && !list[i].second) picked.push_back((fs::path(dir) / list[i].first).string()); finished = !picked.empty(); }
      }
      ImGui::SameLine();
      if (ImGui::Button(TR("Cancel", "キャンセル"), ImVec2(100, 0))) { picked.clear(); finished = true; }
      if (finished) ImGui::CloseCurrentPopup();
      ImGui::EndPopup();
    }
    return finished;
  }
};

// ---------------------------------------------------------------- audio audition
struct Audition
{
  SDL_AudioDeviceID dev = 0;
  bool init()
  {
    SDL_AudioSpec w{}, h{}; w.freq = 48000; w.format = AUDIO_S16SYS; w.channels = 1; w.samples = 1024;
    dev = SDL_OpenAudioDevice(nullptr, 0, &w, &h, 0);
    if (!dev) return false;
    SDL_PauseAudioDevice(dev, 0); return true;
  }
  void stop() { if (dev) SDL_ClearQueuedAudio(dev); }
  void play(const std::vector<float> &x, double rate, double gain = 1.0)
  {
    if (!dev || x.empty()) return;
    std::vector<float> y = pvi::resample(x, rate, 48000);
    std::vector<int16_t> o(y.size());
    for (size_t i = 0; i < y.size(); i++) o[i] = (int16_t)std::lrint(std::max(-1.0, std::min(1.0, y[i] * gain)) * 32767.0);
    SDL_ClearQueuedAudio(dev);
    SDL_QueueAudio(dev, o.data(), (Uint32)(o.size() * 2));
  }
};

// ---------------------------------------------------------------- model
struct Sample
{
  std::string path;
  pvi::Audio au; bool loaded = false; std::string err;
  pvi::Converted cv; bool converted = false;
  pvi::Entry entry{0, 0};
};

struct App
{
  std::vector<Sample> samples; int cur = -1;
  // conversion settings
  float rate = 16000; bool use_delta = false; int delta_hex = 0x49BA;
  float gain_db = 0; bool normalize = false; float norm_db = -1;
  // result
  pvi::Bytes pvi_file; std::vector<pvi::Entry> entries; bool pvi_ok = false; bool dirty = true; std::string pvi_msg;
  // pack
  char nsf_path[1024] = ""; char pvi_in_path[1024] = ""; bool use_built_pvi = true; char manifest[2048] = ""; char out_path[1024] = "";
  std::string pack_msg;
  std::string log;
  Browser br; int br_purpose = 0;   // 1 add wav, 2 save pvi, 3 nsf, 4 pvi in, 5 out nsfp
  std::string last_dir;
  Audition au;

  unsigned delta() const { return use_delta ? (unsigned)std::min(65535, std::max(1, delta_hex)) : pvi::delta_n_for(rate); }
  pvi::Settings settings() const
  {
    pvi::Settings s; s.delta = delta(); s.gain_db = gain_db; s.normalize = normalize; s.norm_db = norm_db; return s;
  }

  void add_wav(const std::string &p)
  {
    Sample s; s.path = p; s.loaded = pvi::read_wav(p, s.au, s.err);
    if (!s.loaded) log = p + ": " + s.err;
    samples.push_back(std::move(s)); dirty = true;
  }
  void add_file(const std::string &p)
  {
    std::string e = lower_ext(p);
    if (e == ".wav") add_wav(p);
    else if (e == ".nsf" || e == ".nsfe") snprintf(nsf_path, sizeof nsf_path, "%s", p.c_str());
    else if (e == ".pvi") { snprintf(pvi_in_path, sizeof pvi_in_path, "%s", p.c_str()); use_built_pvi = false; }
    else log = std::string("unsupported file: ") + p;
    last_dir = fs::path(p).parent_path().string();
  }

  void convert_all()
  {
    pvi_ok = false; pvi_msg.clear();
    std::vector<pvi::Bytes> blobs; pvi::Settings st = settings();
    for (auto &s : samples)
    {
      if (!s.loaded) { pvi_msg = s.path + ": " + s.err; return; }
      s.cv = pvi::convert(s.au, st); s.converted = true; blobs.push_back(s.cv.enc);
    }
    if (blobs.empty()) { pvi_msg = TR("No samples.", "サンプルがありません。"); return; }
    std::string err;
    if (!pvi::build(blobs, delta(), pvi_file, entries, err)) { pvi_msg = err; return; }
    for (size_t i = 0; i < samples.size(); i++) samples[i].entry = entries[i];
    pvi_ok = true; dirty = false;
    char b[256]; snprintf(b, sizeof b, TR("PVI built: %zu bytes, %zu entries, last end unit 0x%04X", "PVI を作成: %zu バイト、%zu 件、最後の終了ユニット 0x%04X"),
                          pvi_file.size(), entries.size(), entries.back().end);
    pvi_msg = b;
  }

  void do_pack()
  {
    pack_msg.clear(); std::string err; nsfp::Bytes nsf, pv;
    if (!nsf_path[0]) { pack_msg = TR("Choose an NSF.", "NSF を選んでください。"); return; }
    if (!slurp(nsf_path, nsf, err)) { pack_msg = err; return; }
    if (!out_path[0]) { pack_msg = TR("Choose an output file.", "出力ファイルを指定してください。"); return; }
    bool with_pvi = false;
    if (use_built_pvi)
    {
      if (dirty || !pvi_ok) convert_all();
      if (pvi_ok) { pv = pvi_file; with_pvi = true; }
      else if (!samples.empty()) { pack_msg = pvi_msg; return; }
    }
    else if (pvi_in_path[0]) { if (!slurp(pvi_in_path, pv, err)) { pack_msg = err; return; } with_pvi = true; }
    if (with_pvi) { size_t off; if (!nsfp::pvi_data_area(pv, off, err)) { pack_msg = std::string("PVI: ") + err; return; } }
    std::vector<nsfp::Chunk> ch;
    ch.push_back({{'N', 'S', 'F', ' '}, nsfp::FLAG_CRITICAL, nsf});
    if (with_pvi) ch.push_back({{'F', '4', 'A', ' '}, nsfp::FLAG_CRITICAL, pv});
    if (manifest[0]) { std::string m = manifest; ch.push_back({{'M', 'N', 'F', 'T'}, 0, nsfp::Bytes(m.begin(), m.end())}); }
    nsfp::Bytes out = nsfp::build(ch);
    // read back with the same reader the emulator uses
    nsfp::Parsed pr;
    if (!nsfp::parse(out.data(), out.size(), pr, err)) { pack_msg = "self-check failed: " + err; return; }
    if (!spit(out_path, out, err)) { pack_msg = err; return; }
    char b[512]; snprintf(b, sizeof b, TR("Wrote %s (%zu bytes, NSF %zu B%s)", "書き出しました: %s(%zu バイト、NSF %zu B%s)"), out_path, out.size(), nsf.size(), with_pvi ? TR(", with F4A data", "、F4A データあり") : TR(", no F4A data", "、F4A データなし"));
    pack_msg = b;
  }
};

// ---------------------------------------------------------------- UI
static void ui_samples(App &a)
{
  ImGui::SeparatorText(TR("1. Samples (WAV)  -> PVI", "1. サンプル(WAV)→ PVI"));
  if (ImGui::Button(TR("Add WAV...", "WAV を追加...")))
  { a.br.start(TR("Add WAV files", "WAV を追加"), ".wav", false, true, a.last_dir); a.br_purpose = 1; }
  ImGui::SameLine(); ImGui::TextDisabled("%s", TR("(or drop files onto the window)", "(ウィンドウにファイルをドロップしても追加できます)"));

  ImGui::BeginChild("samples", ImVec2(0, 200), true);
  if (ImGui::BeginTable("t", 8, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_ScrollY))
  {
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("#"); ImGui::TableSetupColumn(TR("Name", "名前"), ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn(TR("In Hz", "入力Hz")); ImGui::TableSetupColumn(TR("Start", "開始"));
    ImGui::TableSetupColumn(TR("End", "終了")); ImGui::TableSetupColumn(TR("Units", "ユニット"));
    ImGui::TableSetupColumn("SNR dB"); ImGui::TableSetupColumn(TR("Peak", "ピーク"));
    ImGui::TableHeadersRow();
    for (size_t i = 0; i < a.samples.size(); i++)
    {
      Sample &s = a.samples[i];
      ImGui::TableNextRow(); ImGui::TableNextColumn();
      char id[32]; snprintf(id, sizeof id, "%zu##r%zu", i, i);
      if (ImGui::Selectable(id, a.cur == (int)i, ImGuiSelectableFlags_SpanAllColumns)) a.cur = (int)i;
      ImGui::TableNextColumn(); ImGui::TextUnformatted(base_name(s.path).c_str());
      ImGui::TableNextColumn(); if (s.loaded) ImGui::Text("%.0f", s.au.rate); else ImGui::TextColored(ImVec4(1, .4f, .4f, 1), "ERR");
      bool ok = s.converted && !a.dirty;
      ImGui::TableNextColumn(); if (ok) ImGui::Text("%04X", s.entry.start);
      ImGui::TableNextColumn(); if (ok) ImGui::Text("%04X", s.entry.end);
      ImGui::TableNextColumn(); if (ok) ImGui::Text("%zu", s.cv.units);
      ImGui::TableNextColumn(); if (ok) ImGui::Text("%.1f", s.cv.snr);
      ImGui::TableNextColumn(); if (ok) { if (s.cv.clipped) ImGui::TextColored(ImVec4(1, .5f, 0, 1), "%.0f CLIP", s.cv.peak); else ImGui::Text("%.0f", s.cv.peak); }
    }
    ImGui::EndTable();
  }
  ImGui::EndChild();

  int n = (int)a.samples.size(); bool has = a.cur >= 0 && a.cur < n;
  ImGui::BeginDisabled(!has);
  if (ImGui::Button(TR("Remove", "削除"))) { a.samples.erase(a.samples.begin() + a.cur); a.cur = std::min(a.cur, (int)a.samples.size() - 1); a.dirty = true; has = false; }
  ImGui::SameLine();
  if (ImGui::Button(TR("Up", "上へ")) && a.cur > 0) { std::swap(a.samples[a.cur], a.samples[a.cur - 1]); a.cur--; a.dirty = true; }
  ImGui::SameLine();
  if (ImGui::Button(TR("Down", "下へ")) && a.cur + 1 < (int)a.samples.size()) { std::swap(a.samples[a.cur], a.samples[a.cur + 1]); a.cur++; a.dirty = true; }
  ImGui::EndDisabled();
  has = a.cur >= 0 && a.cur < (int)a.samples.size();
  ImGui::SameLine(); ImGui::Text("   %s", TR("Listen:", "試聴:"));
  ImGui::SameLine(); ImGui::BeginDisabled(!has || !a.samples[a.cur].loaded);
  if (ImGui::Button(TR("Original", "元の音")) && has) a.au.play(a.samples[a.cur].au.s, a.samples[a.cur].au.rate);
  ImGui::EndDisabled();
  ImGui::SameLine(); ImGui::BeginDisabled(!has || !a.samples[a.cur].converted || a.dirty);
  if (ImGui::Button(TR("As F4A plays it", "F4A で鳴る音")) && has)
  {
    Sample &s = a.samples[a.cur]; size_t n2 = std::min(s.cv.decoded.size(), s.cv.target.size());
    std::vector<float> f(n2); for (size_t i = 0; i < n2; i++) f[i] = s.cv.decoded[i] / 32768.0f;
    a.au.play(f, pvi::rate_of(a.delta()));
  }
  ImGui::EndDisabled();
  ImGui::SameLine(); if (ImGui::Button(TR("Stop", "停止"))) a.au.stop();

  // settings
  ImGui::Spacing();
  bool ch = false;
  ch |= ImGui::Checkbox(TR("Give Delta-N directly", "Delta-N を直接指定"), &a.use_delta);
  if (a.use_delta)
  {
    ImGui::SameLine(); ImGui::SetNextItemWidth(110);
    ch |= ImGui::InputInt("##dn", &a.delta_hex, 1, 256, ImGuiInputTextFlags_CharsHexadecimal);
    a.delta_hex = std::min(65535, std::max(1, a.delta_hex));
  }
  else
  {
    ImGui::SetNextItemWidth(160);
    ch |= ImGui::InputFloat(TR("Sampling rate (Hz)", "サンプリングレート(Hz)"), &a.rate, 100, 1000, "%.0f");
    a.rate = std::min(55555.0f, std::max(500.0f, a.rate));
    ImGui::SameLine();
    if (ImGui::SmallButton("8k")) { a.rate = 8000; ch = true; }
    ImGui::SameLine(); if (ImGui::SmallButton("16k")) { a.rate = 16000; ch = true; }
    ImGui::SameLine(); if (ImGui::SmallButton("22.05k")) { a.rate = 22050; ch = true; }
    ImGui::SameLine(); if (ImGui::SmallButton("32k")) { a.rate = 32000; ch = true; }
    ImGui::SameLine(); if (ImGui::SmallButton("44.1k")) { a.rate = 44100; ch = true; }
  }
  ImGui::Text("  -> Delta-N 0x%04X = %.1f Hz  (%s)", a.delta(), pvi::rate_of(a.delta()), TR("the real rate F4A will play at", "F4A が実際に鳴らすレート"));
  ImGui::SetNextItemWidth(160); ch |= ImGui::InputFloat(TR("Gain (dB)", "ゲイン(dB)"), &a.gain_db, 0.5f, 3, "%.1f");
  ch |= ImGui::Checkbox(TR("Normalize each sample to", "各サンプルを正規化:"), &a.normalize);
  ImGui::SameLine(); ImGui::BeginDisabled(!a.normalize); ImGui::SetNextItemWidth(100);
  ch |= ImGui::InputFloat("dBFS##n", &a.norm_db, 0.5f, 3, "%.1f"); ImGui::EndDisabled();
  if (ch) a.dirty = true;

  if (ImGui::Button(TR("Convert", "変換"), ImVec2(120, 0))) a.convert_all();
  ImGui::SameLine();
  ImGui::BeginDisabled(!a.pvi_ok || a.dirty);
  if (ImGui::Button(TR("Save PVI...", "PVI を保存...")))
  { a.br.start(TR("Save PVI", "PVI を保存"), ".pvi", true, false, a.last_dir, "out.pvi"); a.br_purpose = 2; }
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (a.dirty && !a.samples.empty()) ImGui::TextColored(ImVec4(1, .8f, .3f, 1), "%s", TR("(settings changed: convert again)", "(設定が変わりました。再変換してください)"));
  else ImGui::TextUnformatted(a.pvi_msg.c_str());
}

static void ui_pack(App &a)
{
  ImGui::SeparatorText(TR("2. Pack NSFP", "2. NSFP を作る"));
  ImGui::SetNextItemWidth(-130); ImGui::InputText("##nsf", a.nsf_path, sizeof a.nsf_path); ImGui::SameLine();
  if (ImGui::Button(TR("NSF...##b", "NSF を選ぶ..."))) { a.br.start(TR("Choose NSF", "NSF を選ぶ"), ".nsf;.nsfe", false, false, a.last_dir); a.br_purpose = 3; }
  if (ImGui::RadioButton(TR("Use the PVI converted above", "上で変換した PVI を使う"), a.use_built_pvi)) a.use_built_pvi = true;
  if (ImGui::RadioButton(TR("Use an existing PVI file", "既存の PVI ファイルを使う"), !a.use_built_pvi)) a.use_built_pvi = false;
  if (!a.use_built_pvi)
  {
    ImGui::SetNextItemWidth(-130); ImGui::InputText("##pvi", a.pvi_in_path, sizeof a.pvi_in_path); ImGui::SameLine();
    if (ImGui::Button(TR("PVI...##b", "PVI を選ぶ..."))) { a.br.start(TR("Choose PVI", "PVI を選ぶ"), ".pvi", false, false, a.last_dir); a.br_purpose = 4; }
  }
  ImGui::TextUnformatted(TR("Manifest (key=value per line, optional)", "マニフェスト(1行に key=value、省略可)"));
  ImGui::InputTextMultiline("##manifest", a.manifest, sizeof a.manifest, ImVec2(-1, 60));
  ImGui::SetNextItemWidth(-130); ImGui::InputText("##out", a.out_path, sizeof a.out_path); ImGui::SameLine();
  if (ImGui::Button(TR("Output...##b", "出力先..."))) { a.br.start(TR("Save NSFP", "NSFP を保存"), ".nsfp", true, false, a.last_dir, "out.nsfp"); a.br_purpose = 5; }
  if (ImGui::Button(TR("Write NSFP", "NSFP を書き出す"), ImVec2(160, 0))) a.do_pack();
  ImGui::TextWrapped("%s", a.pack_msg.c_str());
  if (!a.log.empty()) ImGui::TextColored(ImVec4(1, .5f, .4f, 1), "%s", a.log.c_str());
}

static std::string find_jp_font()
{
  const char *c[] = {
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc", "/usr/share/fonts/truetype/droid/DroidSansFallbackFull.ttf",
    "C:/Windows/Fonts/YuGothR.ttc", "C:/Windows/Fonts/meiryo.ttc", "C:/Windows/Fonts/msgothic.ttc",
    "/System/Library/Fonts/ヒラギノ角ゴシック W3.ttc", "/System/Library/Fonts/Hiragino Sans GB.ttc", nullptr };
  for (int i = 0; c[i]; i++) { std::error_code ec; if (fs::exists(c[i], ec)) return c[i]; }
  return "";
}

int main(int argc, char **argv)
{
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_Window *win = SDL_CreateWindow("F4A Studio", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 820, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }
  SDL_GLContext gl = SDL_GL_CreateContext(win);
  if (!gl) { fprintf(stderr, "GL context: %s\n", SDL_GetError()); return 1; }
  SDL_GL_MakeCurrent(win, gl); SDL_GL_SetSwapInterval(1);

  IMGUI_CHECKVERSION(); ImGui::CreateContext();
  ImGuiIO &io = ImGui::GetIO(); io.IniFilename = nullptr;
  ImGui::StyleColorsDark();
  { ImGuiStyle &st = ImGui::GetStyle(); st.FrameBorderSize = 1; st.Colors[ImGuiCol_FrameBg] = ImVec4(.22f, .24f, .30f, 1); st.Colors[ImGuiCol_CheckMark] = ImVec4(.4f, .8f, 1, 1); }
  std::string jp = find_jp_font();
  if (!jp.empty() && io.Fonts->AddFontFromFileTTF(jp.c_str(), 17.0f)) g_ja = true;
  ImGui_ImplSDL2_InitForOpenGL(win, gl); ImGui_ImplOpenGL3_Init("#version 130");

  App app; app.au.init();
  { std::error_code ec; app.last_dir = fs::current_path(ec).string(); }

  // command line: files to add; "--pack OUT.nsfp" (with an .nsf among the files) packs without opening the UI
  std::string headless_out;
  for (int i = 1; i < argc; i++)
  {
    if (std::string(argv[i]) == "--pack" && i + 1 < argc) headless_out = argv[++i]; else app.add_file(argv[i]);
  }
  if (argc > 1) app.convert_all();
  if (!headless_out.empty())
  {
    snprintf(app.out_path, sizeof app.out_path, "%s", headless_out.c_str());
    app.do_pack(); printf("%s\n", app.pack_msg.c_str());
    return app.pack_msg.rfind("Wrote", 0) == 0 || app.pack_msg.rfind("\xe6\x9b\xb8", 0) == 0 ? 0 : 1;
  }

  bool run = true;
  while (run)
  {
    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
      ImGui_ImplSDL2_ProcessEvent(&e);
      if (e.type == SDL_QUIT) run = false;
      if (e.type == SDL_DROPFILE) { app.add_file(e.drop.file); SDL_free(e.drop.file); }
    }
    ImGui_ImplOpenGL3_NewFrame(); ImGui_ImplSDL2_NewFrame(); ImGui::NewFrame();
    ImGui::SetNextWindowPos(ImVec2(0, 0)); ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("main", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);
    ui_samples(app); ImGui::Spacing(); ui_pack(app);
    if (app.br.ui() && !app.br.picked.empty())
    {
      const std::vector<std::string> &p = app.br.picked;
      app.last_dir = app.br.dir;
      switch (app.br_purpose)
      {
      case 1: for (auto &f : p) app.add_wav(f); break;
      case 2: { std::string path = p[0]; if (lower_ext(path) != ".pvi") path += ".pvi"; std::string err;
                if (!spit(path, app.pvi_file, err)) app.pvi_msg = err; else app.pvi_msg = std::string(TR("Saved ", "保存しました: ")) + path; } break;
      case 3: snprintf(app.nsf_path, sizeof app.nsf_path, "%s", p[0].c_str()); break;
      case 4: snprintf(app.pvi_in_path, sizeof app.pvi_in_path, "%s", p[0].c_str()); break;
      case 5: { std::string path = p[0]; if (lower_ext(path) != ".nsfp") path += ".nsfp"; snprintf(app.out_path, sizeof app.out_path, "%s", path.c_str()); } break;
      }
    }
    ImGui::End();
    ImGui::Render();
    glViewport(0, 0, (int)io.DisplaySize.x * (int)io.DisplayFramebufferScale.x / 1, (int)io.DisplaySize.y * (int)io.DisplayFramebufferScale.y / 1);
    glClearColor(0.1f, 0.1f, 0.12f, 1); glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    SDL_GL_SwapWindow(win);
  }
  ImGui_ImplOpenGL3_Shutdown(); ImGui_ImplSDL2_Shutdown(); ImGui::DestroyContext();
  SDL_GL_DeleteContext(gl); SDL_DestroyWindow(win); SDL_Quit();
  return 0;
}
