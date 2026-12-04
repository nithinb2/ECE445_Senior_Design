# Variable Speed Running Music Device

**ECE 445 Senior Design, Fall 2026 · Team 40**
Nithin Boopalan · Weston Heard · Alan Wan · TA: Jianchong Chen

A waist-clipped music player that matches the music to a runner's pace. An IMU measures cadence (steps per minute), and an STM32 picks a song with a similar tempo and time-stretches it (WSOLA, pitch unchanged) so the beat lines up with the runner's steps. In **Follow** mode the music follows the runner; in **Target** mode it holds a chosen pace and muffles the music when the runner drifts off it.

| | |
|---|---|
| Design document | [`docs/Design_Document_40.pdf`](docs/Design_Document_40.pdf) |
| Lab notebooks | [Alan Wan](notebooks/alan/README.md) |
| Schematic and PCB | [`hardware/team40/`](hardware/team40/) (KiCad 9) |
| Firmware | [`firmware/team40/`](firmware/team40/) (STM32CubeIDE) |

## Status

| Block | State |
|---|---|
| Power | Runs from a bench supply or a battery through an external 3.3 V regulator; the on-board converter's inductor (L301) needs replacing |
| MCU, OLED, buttons | Working |
| microSD (SDIO) | Working: 18 songs, about 1.9 MB/s reads |
| Audio (DAC, amp, jack) | Working |
| Cadence and playback | Working on the board with button-set cadence (mode 2) and with recorded IMU data from the SD card (mode 4) |
| IMU | Not responding (reads 0x00); board, wiring and firmware verified, see the notebook |

## Repository layout

| Path | Contents |
|---|---|
| `notebooks/` | Lab notebooks, one folder per team member |
| `docs/Design_Document_40.pdf` | Team design document |
| `docs/course/` | ECE 445 PCB checklist and PCBway Gerber check guide (FA25) |
| `firmware/team40/team40.ioc` | STM32CubeMX project (pin assignments and peripheral config) |
| `firmware/team40/Core/` | Firmware: IMU cadence detection, track selection, WSOLA time stretch, SD playback, effects, OLED/buttons UI, UART commands |
| `firmware/team40/test/` | PC tests and simulations for the firmware (gcc) |
| `firmware/team40/demo/` | PC demos: playback through the laptop, and cadence on recorded IMU data |
| `tools/music_prep/` | PC script: converts songs to WAV, detects BPM, writes `INDEX.CSV` for the SD card |
| `tools/music_prep/sd_card/` | SD card contents: `INDEX.CSV`, `CREDITS.txt`, `IMU.BIN` (songs are kept out of git) |
| `tools/imu_data/` | Recorded phone accelerometer data used to test the cadence detector |
| `hardware/stm32f401rb_pinout.png` | MCU pinout from CubeMX |
| `hardware/team40/` | KiCad 9 project: schematic (`team40.kicad_sch` + 6 sheets) and PCB (`team40.kicad_pcb`) |
| `hardware/team40/lib/` | Project symbols (`team40.kicad_sym`) and footprints (`team40.pretty`) for the ICM-42688-P, TPS63020 and EXLA1V0402 inductor |
| `hardware/team40/gerbers/` | Gerber and drill files plotted from the PCB |
| `hardware/team40/team40_gerbers.zip` | Same files zipped for the PCB order |
| `hardware/team40/BOM.csv` | Parts list grouped by assembly stage, generated from the PCB |
| `hardware/team40/assembly_guide.html` | Interactive placement guide: open in a browser, click a part line to see where it goes |

## PCB

| | |
|---|---|
| Size | 60 × 80 mm, 2 layers, 1.6 mm, 4 × M3 mounting holes |
| Rules | 0.2 mm signal / 0.5 mm power traces, 0.18 mm clearance, 0.3 mm min drill |
| Ground | GND pour on both layers |
| Edges | USB-C and microSD on the bottom, 3.5 mm jack on the top, power switch and battery connector on the left |
| Front | OLED module on a 1×4 socket above the MCU, D-pad below it, SWD/UART/BOOT0 headers top left |
| Checks | DRC: 0 errors, 0 unconnected; schematic parity: 0 issues |

The sheets are MCU (2), Power (3), Motion (4), Storage (5), Audio (6) and UI (7). Reference designators follow the sheet number (e.g. R3xx is on the Power sheet).

## Firmware

STM32CubeIDE project from `firmware/team40/team40.ioc`. Everything below lives in `Core/` and survives CubeMX code generation.

| File | Job |
|---|---|
| `app.c` | Main loop: audio refill first, IMU every 20 ms, cadence and battery every 250 ms, screen at 2 Hz |
| `bringup.c` | Board bring-up checks printed over UART, plus a playback test |
| `imu.c`, `imu_fifo.c` | ICM-42688-P on SPI1: ±16 g, 200 Hz, FIFO stream, overflow/clip/lost-sensor detection, measured sample rate |
| `cadence.c` | Gravity low-pass, projection, 0.7–5 Hz band-pass, 4 s autocorrelation (running range first, then walking), parabolic peak refined with the 2- and 3-step peaks |
| `music.c` | Follow and Target modes, track choice, stretch ratio, track switching, next/previous |
| `player.c` | Streams a WAV from the SD card through WSOLA and effects into I2S2 DMA; underrun counter |
| `wsola.c` | Fixed-point WSOLA tempo change, 0.90–1.10, pitch unchanged |
| `audio_fx.c` | 16-step volume (3 dB steps) and the Target-mode low-pass |
| `track_index.c`, `track_select.c`, `wav.c` | `INDEX.CSV`, track matching (also half/double time) within ±10%, WAV headers |
| `buttons.c` | 5 ms sampling in SysTick, 4-sample debounce, 2 s hold, auto-repeat |
| `oled.c`, `gfx.c`, `font.c`, `ui.c` | SSD1306 driver that sends only changed 32-byte chunks, drawing, screen layout |
| `power.c` | Battery voltage and %, shutdown at 3.30 V |
| `console.c`, `control.c` | Interrupt-driven UART, commands and status log |

### Running it

`Core/Inc/app.h` picks what runs with `#define FW_MODE`. main.c already calls the right one.

| FW_MODE | Runs |
|---|---|
| 0 | Player in Follow mode, cadence from the IMU. Music starts by itself, PLAY is unused |
| 1 | Bring-up checks (start here on a new board) |
| 2 | Same as 0, but LEFT/RIGHT set the cadence (starts at 150 spm, steps of 10, 80–200), for demos without the IMU |
| 3 | Full player: PLAY play/pause, hold PLAY for Target mode |
| 4 | Same as 0, but the cadence comes from a recording, `IMU.BIN` on the SD card, played at 200 Hz in place of the IMU (loops at the end). PLAY pauses and resumes the music and the recording in place. Hold PLAY to switch to manual cadence at the current value (LEFT/RIGHT step to the next multiple of 10, e.g. 158 → 160 → 170); hold PLAY again to go back to the recording from its start |

Controls:

| Button | FW_MODE 0 | FW_MODE 2 | FW_MODE 3, Follow | FW_MODE 3, Target |
|---|---|---|---|---|
| PLAY | – | – | Play / pause. Hold 2 s: switch mode | same |
| UP / DOWN | Volume (0–15) | Volume | Volume | Volume |
| RIGHT / LEFT | Next / previous track | Cadence ±10 spm | Next / previous track | Target cadence ±1 (140–190), hold to repeat |

In Follow mode the tempo follows the runner, moving at most 4 BPM per second, and switches tracks when the stretch would leave 0.90–1.10. In Target mode the music holds the target tempo; more than 3 spm off target starts muffling the music with a low-pass filter that is strongest at 15 spm off, and it clears again as the runner gets back on pace.

The screen shows the mode, battery, cadence (big), playback tempo and stretch, song title with progress, play state and volume. Hold UP + DOWN for 1 s to switch to a debug screen (cadence status and quality, IMU rate and fault counters, track and stretch, low-pass cutoff, underruns, longest refill time, battery voltage, live acceleration), and again to switch back.

### Bring-up test

`bringup.c` runs once at power-up and prints PASS/FAIL for each block over the UART header J203 (115200 8N1) and on the OLED: clock source, VSYS voltage, OLED, IMU, SD card and INDEX.CSV (the line under the grid shows the IMU ID and, if mounting fails, `mnt<FatFs code> e<SD error>`; the bottom line shows the last button pressed), then a 441 Hz tone left/right/both. If the SD card has tracks it then plays the first one: UP/DOWN change the tempo ratio, PLAY pauses, RIGHT skips. The LED blinks slowly when everything passed, quickly when a check failed, and very fast and steady if a HAL init failed. If the 8 MHz crystal doesn't start, the clock falls back to the internal 16 MHz oscillator (still 84 MHz). The `clock` entry is information only: `xtal` means the crystal is running, `int` means the internal oscillator.

Wire a 3.3 V USB-UART adapter to J203 (adapter RX to board TX/PA2, adapter TX to board RX/PA3, GND to GND, leave its VCC unconnected) and open the COM port at 115200 in PuTTY, Tera Term, or the STM32CubeIDE terminal.

If `f_mount` fails, raise SDIO → Clock divider in CubeMX (e.g. 4) and try again.

### UART commands (player)

Same port. Type `help` for the list.

| Command | Does |
|---|---|
| `stat` | One status line: cadence, track, track BPM, multiplier, ratio, playback tempo, error vs cadence, low-pass cutoff, volume, underruns, switches, longest refill time, battery |
| `log 250` | Status line every 250 ms (`log 0` stops) |
| `cad 170` / `cad off` | Simulated cadence instead of the IMU |
| `mode follow` / `mode target`, `target 175`, `vol 8` | Settings |
| `play`, `pause`, `next`, `prev` | Playback |
| `imu` | Sample count, measured rate, overflow/clip/comm counters, cadence detector status |
| `reset` | Clear underrun, switch and load counters |

The design document's verification steps map onto these: `cad 150` / `170` / `190` with `log` for the ±1 BPM check, `cad 160` then `cad 175` for the 10 s convergence, a `cad` sweep 140→190 watching `ratio` and `trk`, and `und=` after 10 minutes of playback for dropouts. Faults (clipped samples, FIFO overflow, lost sensor) print as they happen.

### Timing

The audio has 23.2 ms to refill each DMA half. Estimated on the Cortex-M4 (instruction counts at 1.5 cycles each): WSOLA plus effects 7.7 ms per half, cadence estimate 4.7 ms, screen redraw 0.8 ms, each OLED chunk 0.8 ms at 400 kHz. `wsola.c`, `audio_fx.c`, `cadence.c` and `gfx.c` force `-O2` with a pragma so the Debug build keeps up too. `fill_ms=` in the status line is the measured worst refill.

If the OLED glitches, set `OLED_I2C_HZ` in `oled.h` to 100000. For an SH1106-based module set `OLED_COL_OFFSET` to 2.

### PC tests

```
cd firmware/team40/test
gcc '@build.rsp'
./test_main
./test_main --wav
```

Needs gcc (WinLibs, MSYS2 or WSL on Windows). Covers INDEX.CSV parsing, track matching, WAV headers, WSOLA tempo, IMU FIFO parsing, button debounce, volume and low-pass, battery curve, screen layouts, cadence detection on simulated running and walking (accuracy, 6 s settling, faults), the IMU driver against a simulated sensor on SPI, and a playback simulation that runs the design document's tempo checks through the UART commands. `--wav` also writes the stretched drum loops, the simulated output `sim_output.wav`, and the screens as `.pbm` images.

### Demo

Plays a song through the laptop speakers using the firmware's own playback code (music, player, WSOLA), with the arrow keys standing in for the runner's cadence. Run in a VS Code terminal:

```
cd firmware/team40/demo
gcc '@build.rsp'
./demo
```

UP/DOWN change the cadence by 1 spm, RIGHT/LEFT by 5, N skips to the next song, SPACE pauses, Q quits. The status line shows the cadence, the song's tempo, the stretch ratio and the tempo the music is playing at. It plays the six 30-second clips in `tools/music_prep/demo/songs` (130–190 BPM, so together they follow 117–209 spm; credits in `CREDITS.txt`). `./demo song.wav 128` plays one WAV at its BPM, `./demo <folder>` plays a folder made by `music_prep prep`, and `./demo --render` writes a scripted run to `demo_out.wav` instead of playing live.

### Cadence on recorded data

`cadence_demo` runs recorded accelerometer data through the firmware's cadence detector (`cadence.c`) and compares it with an independent spectral estimate. It reads a [Sensor Logger](https://www.tszheichoi.com/sensorlogger) recording (`AccelerometerUncalibrated.csv`, which keeps gravity) or any CSV with `seconds_elapsed`, `x`, `y`, `z`, resamples it to 200 Hz and rounds it to the IMU's ±16 g scale, so the detector sees what it would see on the board.

```
cd firmware/team40/demo
gcc '@cadence.rsp'
./cadence_demo                        # the phone run in tools/imu_data/phone_run
./cadence_demo <folder or .csv> --bin IMU.BIN
```

It prints the cadence every 5 s, a 10 s summary and the agreement with the reference, and writes `cadence_out.csv`. `--bin` also writes `IMU.BIN`: copy it to the SD card root and flash `FW_MODE 4` to drive the player on the board from the recording. The included phone run steps from 120 to 190 spm in 10 spm stages; the detector is valid 97% of the time and matches each stage within about 1–2 spm.

## Music prep

`tools/music_prep` runs on a PC and prepares the SD card. Needs Python 3.10+ and [ffmpeg](https://ffmpeg.org/download.html) on your PATH.

```
cd tools/music_prep
pip install -r requirements.txt
python -m music_prep prep <songs folder> <SD card or output folder>
python -m music_prep analyze song.wav
python -m music_prep stretch in.wav out.wav 1.05
python -m pytest
```

`python demo.py` stretches the sample song in `demo/` (Vibe Ace by Kevin MacLeod, incompetech.com, CC BY 4.0) to 0.90×, 1.00× and 1.10× and writes the results to `demo/out/`.

`prep` converts every song to 16-bit, 44.1 kHz stereo WAV named `TRK001.WAV`, `TRK002.WAV`, … and writes `INDEX.CSV`, sorted by BPM:

| Column | Meaning |
|---|---|
| `file` | WAV name on the card (8.3 so FatFs doesn't need long-name support) |
| `bpm` | Detected tempo. Can be off by an octave, so the firmware also tries half and double |
| `confidence` | How clearly the tempo stands out. Low values are worth checking by ear |
| `first_beat_s` | Time of the first beat, for beat-aligned track switches |
| `duration_s` | Track length |
| `title` | Original file name |

| File | Job |
|---|---|
| `music_prep/audio.py` | ffmpeg conversion, WAV read/write |
| `music_prep/bpm.py` | Onset envelope, autocorrelation tempo estimate, beat phase |
| `music_prep/index.py` | `INDEX.CSV` format |
| `music_prep/match.py` | Track choice and stretch ratio, same rules as `track_select.c` |
| `music_prep/wsola.py` | Floating-point WSOLA reference for `wsola.c` |
| `tests/` | Synthetic drum loops checking tempo within ±1 BPM, beat phase, WSOLA and matching |

## MCU pinout: STM32F401RBT6 (LQFP64)

![STM32F401RB pinout](hardware/stm32f401rb_pinout.png)

| Pin | Function | Peripheral | Connects to |
|---|---|---|---|
| PH0 / PH1 | RCC_OSC_IN / RCC_OSC_OUT | HSE | 8 MHz crystal |
| PA13 / PA14 | SWDIO / SWCLK | SYS (Serial Wire) | SWD debug header |
| PA11 / PA12 | USB_OTG_FS_DM / DP | USB OTG FS | USB-C receptacle (flashing / data) |
| PA2 / PA3 | USART2_TX / RX | USART2 | UART debug/logging header |
| PA5 / PA6 / PA7 | SPI1_SCK / MISO / MOSI | SPI1 | ICM-42688-P IMU |
| PA4 | IMU_CS | GPIO out | ICM-42688-P CS |
| PA1 | IMU_INT | GPIO EXTI | ICM-42688-P INT1 |
| PC8 / PC9 / PC10 / PC11 | SDIO_D0 / D1 / D2 / D3 | SDIO (4-bit) | microSD (DM3AT-SF-PEJ) |
| PC12 / PD2 | SDIO_CK / SDIO_CMD | SDIO | microSD |
| PA8 | SD_DETECT | GPIO in | microSD card-detect switch |
| PB12 / PB13 / PB15 | I2S2_WS / CK / SD | I2S2 | PCM5102A LRCK / BCK / DIN |
| PB14 | DAC_XSMT | GPIO out | PCM5102A XSMT (soft mute) |
| PC6 | AMP_EN | GPIO out | TPA6138A2 mute/enable |
| PB6 / PB7 | I2C1_SCL / SDA | I2C1 | SSD1306 OLED |
| PA0 | VBAT_SENSE | ADC1_IN0 | Battery voltage divider |
| PC0 | BTN_PLAY | GPIO in (active low) | Play/Pause/Mode button |
| PC1 | BTN_UP | GPIO in (active low) | Up button |
| PC2 | BTN_DOWN | GPIO in (active low) | Down button |
| PC4 | BTN_LEFT | GPIO in (active low) | Left button |
| PC5 | BTN_RIGHT | GPIO in (active low) | Right button |
| PB0 | LED | GPIO out | Status LED |
| BOOT0 | BOOT0 | — | Pull-down; USB DFU boot when high at reset |
| NRST | NRST | — | Reset |

Notes:

- The PCM5102A generates its own clock, so I2S2_MCK (PC6) isn't used. PC6 is free to use as AMP_EN.
- USB VBUS sensing is disabled, so PA9 is unused.
