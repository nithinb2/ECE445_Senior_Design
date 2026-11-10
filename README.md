# ECE445_Senior_Design

ECE 445 Team 40: a portable, waist-clipped music player that matches song tempo to the runner's cadence.

## Repository layout

| Path | Contents |
|---|---|
| `docs/Design_Document_40.pdf` | Team design document |
| `docs/course/` | ECE 445 PCB checklist and PCBway Gerber check guide (FA25) |
| `firmware/team40/team40.ioc` | STM32CubeMX project (pin assignments and peripheral config) |
| `firmware/team40/Core/` | Firmware modules: WSOLA time stretch, WAV/SD playback, track index and selection |
| `firmware/team40/test/` | PC tests for the firmware modules (gcc) |
| `tools/music_prep/` | PC script: converts songs to WAV, detects BPM, writes `INDEX.CSV` for the SD card |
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

STM32CubeIDE project from `firmware/team40/team40.ioc`. The playback modules are already in `Core/`; CubeMX keeps them when it generates the rest.

| File | Job |
|---|---|
| `wsola.c` | Fixed-point WSOLA tempo change, 0.90–1.10, pitch unchanged |
| `wav.c` | WAV header parsing (plays 44.1 kHz 16-bit stereo) |
| `track_index.c` | Reads `INDEX.CSV` from the SD card |
| `track_select.c` | Picks the track closest to cadence (also half/double time) within ±10% stretch |
| `player.c` | Streams a WAV from the SD card through WSOLA into I2S2 DMA, controls DAC_XSMT / AMP_EN |
| `bringup.c` | Board bring-up checks printed over UART, plus a playback test with button tempo control |
| `music.c` | Ties cadence to track choice, stretch ratio and track switching |

### CubeMX setup

Do this once in the `.ioc`, then generate code:

1. I2S2 → DMA Settings → add SPI2_TX: DMA1 Stream 4, Circular, Half Word, priority High.
2. SDIO → DMA Settings → add SDIO_RX and SDIO_TX. NVIC → enable SDIO global interrupt.
3. Middleware → FATFS → SD Card. Platform Settings → Detect_SDIO = PA8 (SD_DETECT). Long file names can stay off.
4. Project Manager → Minimum Stack Size 0x1000.

If `f_mount` fails on the first try, raise SDIO → Clock divider (e.g. 4) and retry.

### main.c

```c
/* USER CODE BEGIN Includes */
#include "music.h"

/* USER CODE BEGIN 2 */
music_init();
music_set_cadence(170.0f);   /* fixed until step detection is in */

/* USER CODE BEGIN 3 (inside while (1)) */
music_task();
```

`music_set_cadence()` takes steps per minute; call it from the IMU step detector once that exists.

### Bring-up test

`bringup.c` runs once at power-up and prints PASS/FAIL for each block over the UART header J203 (115200 8N1): clock, VSYS voltage, buttons, OLED, IMU, SD card and INDEX.CSV, then a 441 Hz tone left/right/both. If the SD card has tracks it then plays the first one: UP/DOWN change the tempo ratio, PLAY pauses, RIGHT skips. The LED blinks slowly when everything passed, quickly when a check failed, and very fast and steady if a HAL init failed.

Wire a 3.3 V USB-UART adapter to J203 (adapter RX to board TX/PA2, adapter TX to board RX/PA3, GND to GND, leave its VCC unconnected) and open the COM port at 115200 in PuTTY, Tera Term, or the STM32CubeIDE terminal.

### PC tests

```
cd firmware/team40/test
gcc -std=c11 -Wall -O2 -I../Core/Inc -o test_main test_main.c ../Core/Src/wsola.c ../Core/Src/wav.c ../Core/Src/track_index.c ../Core/Src/track_select.c -lm
./test_main
./test_main --wav
```

Needs gcc (WSL or MSYS2 on Windows). `--wav` also writes a 120 BPM drum loop and its stretched versions so they can be listened to or checked with `python -m music_prep analyze`.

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
