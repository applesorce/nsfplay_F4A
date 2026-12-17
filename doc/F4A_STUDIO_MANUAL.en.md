# F4A Studio Manual

日本語: [F4A_STUDIO_MANUAL.md](F4A_STUDIO_MANUAL.md)

F4A Studio is a GUI tool for making the sound data that F4A plays. F4A is an ADPCM sound source for the Famicom.
It lives in `tools/gui/`. Run `tools/gui/f4a_studio`; build it with `tools/gui/build.sh`.

## 1. Terms first

| Term | Meaning |
|---|---|
| F4A | The fictional expansion sound source of this project. It plays short recordings (drums and so on). The Famicom CPU plays a sound by writing to fixed addresses ($41E0–$41EF) |
| ADPCM | A way to compress sound to 4 bits per sample. F4A uses the same method as the ADPCM-B of the YM2608 |
| WAV / MP3 | Ordinary audio files. The input of this tool |
| PVI | A file format for ADPCM sample banks on the PC-98. F4A uses it as it is. One file holds up to 128 sounds. The output of this tool |
| NSF | A Famicom music file (it contains the song's program) |
| NSFP | One file that holds an NSF and a PVI together. The real file format for F4A |
| Sampling rate | How many values describe one second (Hz). Higher is cleaner, but the data gets bigger |
| Delta-N | The playback-speed value written to an F4A register. It is determined one-to-one by the sampling rate |
| Unit | A block of data. 32 bytes make one unit. F4A addresses count in units |
| Start / End | The unit where a sound begins and the unit where it ends (hexadecimal). The end unit is part of the sound |
| SNR (dB) | How close the sound is before and after compression. Larger is closer to the original. 30 or more is good; around 15 sounds rough |
| Peak | The largest level in the sound (the maximum is 32767) |
| Gain | Raises or lowers the volume (dB). +6 is about twice as loud |
| Normalize | Matches the volume of each sound so that its loudest point reaches a given level |

## 2. Overall flow

```
WAV / MP3 (drum sounds and so on)
   ↓ ① convert with this tool (choose the sampling rate)
PVI (a set of sounds + a table of the start/end of each sound)
   ↓ ② pack together with an NSF
NSFP (NSF + PVI)  → play in an emulator, or on the hardware side
```

- The instructions for playing (which sound, and when) are held by the program inside the NSF. The Famicom CPU cannot read the PVI table, so the program has to **hold the start and end values itself**. The start and end shown in this tool's table are those values.
- There is no tool that makes the NSF itself from this GUI. What exists is `tools/mknsf_f4a.py`, which makes a test NSF from a PVI, and the MML drivers (the last section).

## 3. The screen

### 1. Samples (WAV / MP3) → PVI

- **Add WAV/MP3**: opens a file chooser. Ctrl+click selects several files. You can also drop files onto the window.
- **Open PVI to edit**: choose an existing PVI and its sounds are listed (the list is replaced). You can "Remove" sounds you do not need, reorder them with "Up / Down", "Add" WAV/MP3, and write the result with "Save PVI". The original sound data is used as it is, so there is no loss (there is no "Original" listening and no SNR or peak display for these). Delta-N is filled into the direct-entry field from the opened PVI, and added WAVs are converted at that speed.
- **List**: from the top, the entries become PVI numbers 0, 1, ... Click a row to select it.
  - After conversion the start, end, number of units, SNR and peak are shown. If the peak shows an orange `CLIP`, the sound is too loud and distorts. Lower the gain.
- **Delete / Up / Down**: delete the selected row and reorder. The order becomes the PVI numbers as it is.
- **Audition**
  - Original: the sound before conversion
  - What F4A plays: the converted sound, exactly as F4A will play it. Compare the two to check the degradation.
  - Stop
- **Sampling rate (Hz)**: type a number, or press one of the buttons from 8k to 44.1k. Below it, "Delta-N 0x… = … Hz" is shown. F4A can only use values in fixed steps, so you get a nearby value, not exactly what you typed (16000 becomes 15999.7 Hz).
  - Low values (such as 8k) make small data and lose the high sounds. High values sound cleaner but make the data bigger.
  - **Set Delta-N directly**: for advanced users. Enter it in hexadecimal.
- **Gain (dB)**: the volume of all samples.
- **Normalize each sample**: when checked, the peak of each sample becomes the given dBFS (0 is the maximum; the default is -1).
- **Convert**: press it to convert again after changing a setting. If you leave a change unconverted, "Convert again" is shown.
- **Save PVI**: writes the converted PVI to a file.

### 2. Make an NSFP

- **NSF**: choose the NSF to pack together.
- **PVI selection**: choose "the PVI converted above" (the one made on this screen) or "an existing PVI file" (one you already have).
- **Manifest**: a notes field put into the NSFP (`key=value`, one per line). Optional. **No key is required yet.** For now no program reads its contents, and writing it does not change any behavior. If it is empty, no manifest is put into the NSFP.
- **Output**: the file name of the NSFP to write.
- **Write NSFP**: writes it. Before it finishes, the tool reads the result back with the same loading code as the emulator to check it. The result is shown below.

### 3. Play (the NSF and PVI above)

- **Load and play**: plays the NSF and PVI on the screen (the one converted above, or an existing file) as they are, without writing an NSFP. With an NSF but no PVI, F4A plays as OFF (disabled).
- **Open NSFP**: choose a written NSFP and it takes out the NSF and the F4A data (PVI) inside and plays them at once. The NSF and PVI fields above do not change. Dropping an NSFP file on the window does the same.
- **Pause / From the start / < >**: playback controls, and switching the song (track).
- **F4A volume (dB)**: changes the volume of F4A alone by ±12 dB, relative to the provisional reference (MASTER 0.09).
- **Sound-source checks**: nine sources, from the APU to F4A. An unchecked source is silent. Use it to hear F4A alone, or everything but F4A.
- **Bars**: the output level.
- If you start the GUI with `--play`, it loads and plays at startup.

## 4. Listen to what you made

- "3. Play" in the GUI plays without writing an NSFP. An NSFP you have written can be played with "Open NSFP". To listen without a window, use the following.
- An NSFP, or an NSF (with a same-name `.pvi` next to it), plays with `tools/nsfplay_sdl FILE` (an SDL player; for the keys, see the window's title bar and the top of `tools/nsfplay_sdl.cpp`).
- Make a test NSF: `python3 tools/mknsf_f4a.py in.pvi out.nsf` (it makes a song that plays the sounds of the PVI in order and repeats).
- Write to WAV: `nsfplay/contrib/nsf2wav --track=1 -l 5000 in.nsfp out.wav` (`-l` is the length in milliseconds).

## 5. Use from the command line

It also works without opening the window.

- Make only a PVI: `tools/pvitool/pvi_make -o out.pvi -r 16000 a.wav b.mp3 ...` (all options are described at the top of `pvi_make.cpp`)
  - Build the executable with `g++ -std=c++17 -O2 -o pvi_make tools/pvitool/pvi_make.cpp`.
- Pass files when starting the GUI: `tools/gui/f4a_studio a.wav b.wav x.nsf`
- Make an NSFP with the GUI's processing, without a window: `tools/gui/f4a_studio a.wav b.wav x.nsf --pack out.nsfp`
- Make only an NSFP (you already have a PVI): `tools/nsfp_pack out.nsfp in.nsf in.pvi`

## 6. What is not confirmed, and limits

- The input is WAV and MP3 (told apart by the file extension). MP3 is decoded as MPEG-1/2/2.5 Layer III, and stereo is averaged to mono. When an MP3 is compressed, some silence may be added at the start of the song.
- The GUI can play the NSF and PVI on the screen. A written NSFP file can be opened and played separately with "Open NSFP" (it does not use the NSF and PVI on the screen).
- It has been built and run on Linux only. Windows and Mac are not confirmed.
- The PVI layout follows two PVI files at hand (808.PVI and 909.PVI) and the F4A model. It has not been checked by playing on a real PC-98 player.
- The encoder picks the nearest value for each sample, one at a time. Quiet samples (amplitude around 2000) get a low SNR of 15–17 dB. This is thought to come from the minimum step of ADPCM, but it has not been confirmed.
- **Upper limit of the PVI size**: this tool can make a PVI whose data part is up to 0xFFFE units (about 2MB). **The real hardware, however, loads only up to 0x1FFF00 bytes (65,528 units; the last end address in the table is 0xFFF7)**. A larger PVI is refused with `F4A data too big`. The emulator (nsfplay) plays up to 2MB, so a PVI that plays in the emulator may not load on the real hardware. For the real hardware, keep the data part at 0x1FFF00 bytes or less. A PVI close to 2MB also takes a long time to load.
- The F4A volume (MASTER 0.09) is a provisional value. It will be revisited with real hardware and real songs.

## 7. Related files

- `tools/pvitool/pvilib.h`: the conversion parts (WAV / MP3 reading, rate conversion, ADPCM encoding, PVI building)
- `tools/gui/f4a_studio.cpp`: the GUI itself
- `tools/gui/third_party/imgui/`: the GUI parts (Dear ImGui, MIT license)
- `tools/third_party/minimp3/`: the MP3 decoder (minimp3, CC0)
- `nsfplay/contrib/nsfp.h`, `doc/NSFP_FORMAT.md`: reading and writing NSFP, and its specification

## Make songs in MML (NSD.Lib)

A PVI made with F4A Studio can be played from an MML song. The driver is `nsdlib/` (NSD.Lib with F4A added). The syntax and behavior follow the ADPCM part of FMP v4.

1. Build the driver: `cd nsdlib && ./build_linux.sh nsd_f4a` (this makes `bin/nsd_f4a.bin`).
2. Build the compiler: `cd nsdlib/src/nsc && make`.
3. Write the MML (an example is `nsdlib/sample/f4a/f4a_test.mml`).
   - Choose the driver with `#Code "nsd_f4a.bin"`.
   - `F4A{ "x.pvi"  0, 0  1, 1 }` sets the PVI, and which PVI entry goes with each sample number (`@n`). Delta-N and pan can also be given.
   - FMP's `A` / `E` lines (Start / Stop / Delta-N written as numbers) can also be written inside `F4A{}` (sample numbers are assigned in the order written).
   - The F4A track is `TR6`. Pan is `Pan 0–3` (0 silent, 1 left, 2 right, 3 both; the hardware is mono, so the sound does not change). A note sets the pitch (o5 = the original speed), `@n` selects the sample, `v0–15` is the volume, and with `q` the sample stops at the end of the gate (without it, the sample plays to the end).
4. Compile: `nsc -N -FPout.nsfp song.mml`. This makes an NSF, and an NSFP that includes the PVI. The NSFP can be played as it is in "3. Play" of this GUI.

You can also use ppmck (`ppmck/`, build with `make`). The MML uses `#EX-F4A`, `#F4A-PVI sample.pvi`, `@F4A0 = { 0 }` and track `c`. ppmck makes the NSF, and you pack the NSFP with `tools/nsfp_pack`. For the syntax and behavior, see **`doc/F4A_MML_MANUAL.md`** (both NSD.Lib and ppmck).
