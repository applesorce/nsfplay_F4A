// nsfplay_sdl: a small interactive NSF/NSFP player (SDL2) for trying F4A by ear.
//
//   nsfplay_sdl <file.nsf | file.nsfp> [file.pvi]
//
// If no .pvi is given, a .PVI/.pvi with the same base name beside an NSF is used.
// Keys (click the window first):
//   Left/Right  previous/next track     R  restart track     Space  pause
//   1..9        mute/unmute chip: 1 APU 2 DMC 3 FDS 4 MMC5 5 5B 6 VRC6 7 VRC7 8 N163 9 F4A
//   Up/Down     F4A gain +-1.5 dB       Q/Esc  quit
// The window title shows the state; the bar is the output level.
#include <SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "xgm/xgm.h"
#include "xgm/player/nsf/nsfplay.h"
#include "xgm/player/nsf/nsfconfig.h"
#include "../nsfplay/contrib/nsfp.h"
using namespace xgm;

struct Dev { const char *name; int lo, n; };
static const Dev devs[9] = {{"APU",0,2},{"DMC",2,3},{"FDS",5,1},{"MMC5",6,3},{"5B",9,3},{"VRC6",12,3},{"VRC7",15,6},{"N163",21,8},{"F4A",29,1}};

static bool read_file(const std::string &p, std::vector<uint8_t> &o)
{
  FILE *f = fopen(p.c_str(), "rb"); if (!f) return false;
  uint8_t t[4096]; size_t n; while ((n = fread(t, 1, sizeof t, f)) > 0) o.insert(o.end(), t, t + n);
  fclose(f); return true;
}

static NSF *g_nsf; static NSFPlayerConfig *g_cfg; static NSFPlayer *g_player;
static volatile int g_peak = 0;
static bool g_paused = false;

static void audio_cb(void *, Uint8 *stream, int len)
{
  int16_t *out = (int16_t *)stream; int n = len / 2;
  g_player->Render(out, n);
  int pk = 0; for (int i = 0; i < n; i++) { int v = abs(out[i]); if (v > pk) pk = v; }
  g_peak = pk;
}

int main(int argc, char **argv)
{
  if (argc < 2) { fprintf(stderr, "usage: %s file.nsf|file.nsfp [file.pvi]\n", argv[0]); return 2; }
  static NSF nsf; static NSFPlayerConfig cfg; static NSFPlayer player;
  g_nsf = &nsf; g_cfg = &cfg; g_player = &player;

  std::vector<uint8_t> raw, pvi;
  if (!read_file(argv[1], raw)) { perror(argv[1]); return 1; }
  if (nsfp::is_nsfp(raw.data(), raw.size()))
  {
    nsfp::Parsed pk; std::string err;
    if (!nsfp::parse(raw.data(), raw.size(), pk, err)) { fprintf(stderr, "NSFP: %s\n", err.c_str()); return 1; }
    if (!nsf.Load(pk.nsf.data(), (UINT32)pk.nsf.size())) { fprintf(stderr, "NSF: %s\n", nsf.LoadError()); return 1; }
    nsf.playlist_mode = false; nsf.title_unknown = true; nsf.enable_multi_tracks = true;
    nsf.time_in_ms = nsf.loop_in_ms = nsf.fade_in_ms = nsf.loop_num = -1; nsf.playtime_unknown = true;
    if (pk.has_f4a) pvi = pk.f4a;
  }
  else
  {
    if (!nsf.LoadFile(argv[1])) { fprintf(stderr, "NSF: %s\n", nsf.LoadError()); return 1; }
    if (argc > 2) { if (!read_file(argv[2], pvi)) { perror(argv[2]); return 1; } }
    else
    {
      std::string b = argv[1]; size_t d = b.find_last_of('.'); if (d != std::string::npos) b.resize(d);
      if (!read_file(b + ".PVI", pvi)) read_file(b + ".pvi", pvi);
    }
  }
  nsf.SetDefaults(24 * 3600 * 1000, 0, 1);   // no fade-out / end: play until we stop
  cfg["APU2_OPTION5"] = 0; cfg["APU2_OPTION7"] = 0;
  player.SetConfig(&cfg);
  if (!pvi.empty())
  {
    size_t off; std::string err;
    if (!nsfp::pvi_data_area(pvi, off, err)) { fprintf(stderr, "PVI: %s\n", err.c_str()); return 1; }
    player.SetF4AData(pvi.data() + off, (UINT32)(pvi.size() - off));
  }
  if (!player.Load(&nsf)) { fprintf(stderr, "player load failed\n"); return 1; }

  if (SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO) != 0) { fprintf(stderr, "SDL: %s\n", SDL_GetError()); return 1; }
  SDL_AudioSpec want, have; SDL_zero(want);
  want.freq = 48000; want.format = AUDIO_S16SYS; want.channels = 1; want.samples = 1024; want.callback = audio_cb;
  SDL_AudioDeviceID dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
  if (!dev) { fprintf(stderr, "audio: %s\n", SDL_GetError()); return 1; }
  player.SetPlayFreq(have.freq); player.SetChannels(1);
  int track = nsf.song, total = nsf.total_songs;
  player.SetSong(track); player.Reset();

  SDL_Window *win = SDL_CreateWindow("nsfplay_sdl", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 520, 90, 0);
  SDL_Renderer *ren = SDL_CreateRenderer(win, -1, 0);
  unsigned muted = 0; double f4a_db = 0.0; bool f4a_on = !pvi.empty();
  auto apply = [&]() {
    SDL_LockAudioDevice(dev);
    int mask = 0; for (int i = 0; i < 9; i++) if (muted & (1u << i)) mask |= ((1 << devs[i].n) - 1) << devs[i].lo;
    cfg["MASK"] = mask; player.Notify(-1);
    player.f4a->SetMaster(0.09 * pow(10.0, f4a_db / 20.0));
    SDL_UnlockAudioDevice(dev);
  };
  auto title = [&]() {
    char t[512]; std::string m;
    for (int i = 0; i < 9; i++) { m += (muted & (1u << i)) ? "-" : "+"; m += devs[i].name; m += " "; }
    snprintf(t, sizeof t, "track %d/%d%s | F4A %s gain %+.1f dB | %s| %s", track + 1, total, g_paused ? " [pause]" : "",
             f4a_on ? "on" : "OFF(no PVI)", f4a_db, m.c_str(), nsf.title);
    SDL_SetWindowTitle(win, t);
  };
  apply(); title();
  SDL_PauseAudioDevice(dev, 0);

  bool run = true;
  while (run)
  {
    SDL_Event e;
    while (SDL_PollEvent(&e))
    {
      if (e.type == SDL_QUIT) run = false;
      else if (e.type == SDL_KEYDOWN && !e.key.repeat)
      {
        SDL_Keycode k = e.key.keysym.sym; bool redo = false;
        if (k == SDLK_q || k == SDLK_ESCAPE) run = false;
        else if (k == SDLK_RIGHT || k == SDLK_LEFT || k == SDLK_r)
        {
          if (k == SDLK_RIGHT) track = (track + 1) % total; else if (k == SDLK_LEFT) track = (track + total - 1) % total;
          SDL_LockAudioDevice(dev); player.SetSong(track); player.Reset(); SDL_UnlockAudioDevice(dev); apply(); redo = true;
        }
        else if (k == SDLK_SPACE) { g_paused = !g_paused; SDL_PauseAudioDevice(dev, g_paused); redo = true; }
        else if (k >= SDLK_1 && k <= SDLK_9) { muted ^= 1u << (k - SDLK_1); apply(); redo = true; }
        else if (k == SDLK_UP) { f4a_db += 1.5; apply(); redo = true; }
        else if (k == SDLK_DOWN) { f4a_db -= 1.5; apply(); redo = true; }
        if (redo) title();
      }
    }
    SDL_SetRenderDrawColor(ren, 20, 20, 20, 255); SDL_RenderClear(ren);
    int w = (int)(g_peak * 500.0 / 32768.0);
    SDL_SetRenderDrawColor(ren, 80, 200, 120, 255); SDL_Rect r = {10, 30, w, 30}; SDL_RenderFillRect(ren, &r);
    SDL_RenderPresent(ren); SDL_Delay(30);
  }
  SDL_CloseAudioDevice(dev); SDL_DestroyRenderer(ren); SDL_DestroyWindow(win); SDL_Quit();
  return 0;
}
