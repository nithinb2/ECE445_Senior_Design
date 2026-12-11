# Lab Notebook · Alan Wan

**ECE 445 Senior Design, Fall 2026 · Team 40 · Variable Speed Running Music Device**
Team: Nithin Boopalan, Weston Heard, Alan Wan · TA: Jianchong Chen

Entries are in date order. Figures and equations are numbered through the whole notebook, and references are listed at the end.

## Contents

| Date | Entry |
|---|---|
| 2026-10-07 | [Project idea, system design and schematic](#2026-10-07--project-idea-system-design-and-schematic) |
| 2026-10-15 | [PCB layout and Gerbers](#2026-10-15--pcb-layout-and-gerbers) |
| 2026-11-04 | [Music preparation tool](#2026-11-04--music-preparation-tool) |
| 2026-11-10 | [Firmware project, bring-up test and assembly guide](#2026-11-10--firmware-project-bring-up-test-and-assembly-guide) |
| 2026-11-30 | [Firmware complete and tested off-board](#2026-11-30--firmware-complete-and-tested-off-board) |
| 2026-12-02 | [Board power and first programming](#2026-12-02--board-power-and-first-programming) |
| 2026-12-03 | [Bring-up: clock, buttons, SD card and audio](#2026-12-03--bring-up-clock-buttons-sd-card-and-audio) |
| 2026-12-03 | [Music library on the SD card](#2026-12-03--music-library-on-the-sd-card) |
| 2026-12-04 | [IMU debugging](#2026-12-04--imu-debugging) |
| 2026-12-04 | [Recorded IMU data and replay mode](#2026-12-04--recorded-imu-data-and-replay-mode) |
| 2026-12-04 | [Battery power and battery measurement](#2026-12-04--battery-power-and-battery-measurement) |
| 2026-12-09 | [Final verification](#2026-12-09--final-verification) |
| 2026-12-10 | [Project status and unresolved issues](#2026-12-10--project-status-and-unresolved-issues) |
| | [References](#references) |

---

## 2026-10-07 · Project idea, system design and schematic

> Covers Oct 7–8.

**Objectives**
- Record the project idea.
- Pick the main parts and assign STM32 pins.
- Draw the schematic.

**Project idea (from the proposal and design document).** Most runners carry a phone for music, and a fixed playlist doesn't follow their pace. Cadence (steps per minute) is one of the few things a runner can change, and a higher step rate lowers loads on the ankle, knee and hip [1]. Runners also hold the steadiest cadence when the beat matches their own steps [2].

The device clips to the waistband. An IMU measures cadence, and the player:
- **Follow mode:** picks a song near that tempo and time-stretches it (WSOLA, pitch unchanged) to match the runner exactly.
- **Target mode:** holds a chosen tempo and muffles the music with a low-pass filter when the runner drifts off pace.

**High-level requirements**
1. Cadence within ±1 spm of the true value from 140 to 190 spm.
2. Playback tempo within ±1 BPM of the cadence (or half or double), converging within 10 s after a change of at least 15 spm.
3. At least 2 h of standalone operation.

**Work done**
- Created the repository with the design document, the course PCB checklists and the STM32F401RB pinout.
- Made the CubeMX project (`firmware/team40/team40.ioc`) and fixed its clock setup so I2S runs at an accurate 44.1 kHz.
- Drew the KiCad schematic as six sheets: MCU, Power, Motion, Storage, Audio and UI. Reference designators follow the sheet number, so R3xx is on the Power sheet.

```mermaid
flowchart LR
    BAT[1200 mAh LiPo] --> SW[Slide switch] --> BB[TPS63020<br/>buck-boost 3.3 V]
    USB[USB-C] --> CHG[MCP73831 charger] --> BAT
    BB --> R33[+3.3V] --> FB[Ferrite bead] --> R33A[+3.3VA audio rail]
    IMU[ICM-42688-P IMU] -- SPI --> MCU[STM32F401RBT6]
    SD[microSD] -- SDIO 4-bit --> MCU
    MCU -- I2S --> DAC[PCM5102A DAC] --> RC[RC filter] --> AMP[TPA6138A2 amp] --> JACK[3.5 mm jack]
    MCU -- I2C --> OLED[SSD1306 OLED]
    BTN[5 buttons] --> MCU
```
*Figure 1. System block diagram.*

**Design decisions**

| Choice | Reason |
|---|---|
| STM32F401RBT6, Cortex-M4F at 84 MHz | FPU and DSP instructions for the cadence math and time-stretch; built-in SDIO and I2S |
| ICM-42688-P on SPI, 200 Hz, FIFO | Low noise; the FIFO lets the MCU read samples in batches |
| microSD over 4-bit SDIO, WAV files | 16-bit, 44.1 kHz stereo needs only 176.4 kB/s, and WAV needs no decoder |
| PCM5102A DAC | Makes its own clock from the I2S bit clock and gives 2.1 V RMS from 3.3 V |
| TPA6138A2 headphone amp | Ground-centred output (no output capacitors); gain set by two resistors |
| TPS63020 buck-boost | The cell runs from 4.2 V down to 3.0 V, crossing 3.3 V; a linear regulator drops out near 3.4 V |
| Ferrite-filtered audio rail | Keeps converter and digital noise out of the DAC and amp |

**Calculations**

- Eq. 1. 3.3 V feedback divider (TPS63020 datasheet): R1/R2 = V_OUT/V_FB − 1 = 3.3/0.5 − 1 = 5.6. With R2 = 100 kΩ and R1 = 560 kΩ, V_OUT = 0.5 × (1 + 560/100) = **3.30 V**.
- Eq. 2. Battery current, from a 102 mA typical load with a 1.5× margin, 90% efficiency and a 3.7 V average: I_BAT = (3.3 × 0.102 × 1.5) / (0.9 × 3.7) = **152 mA**.
- Eq. 3. Run time using 75% of 1200 mAh: t = 900 mAh / 152 mA = **5.9 h**. That's above the 2 h requirement.
- Eq. 4. Volume cap: amp gain |G| = R_F/R_IN = 2.2 kΩ / 33 kΩ = 0.067, so V_out,max = 2.1 V × 0.067 = **140 mV RMS**. That's under the 150 mV limit of EN 50332 [4]. The low gain is **intentional**.
- Eq. 5. OLED chunk time: (1 + 1 + 32 bytes) × 9 bits / 400 kHz = **0.765 ms**.
- Eq. 6. Cadence from the autocorrelation lag k: cadence = 60 × f_s / k. At f_s = 200 Hz, 190 spm is k = 63.16. Whole-number lags only reach 190.5 or 187.5 spm, so the error could be up to 1.5 spm.
- Eq. 7. Parabolic peak refinement: δ = 0.5 × (r[k−1] − r[k+1]) / (r[k−1] − 2r[k] + r[k+1]). The design document's tolerance analysis (§2.8) puts the worst-case error at **0.036 spm** after this refinement.

**Follow-up:** lay out the PCB.

---

## 2026-10-15 · PCB layout and Gerbers

**Objectives**
- Finish the footprints.
- Route the board.
- Produce Gerbers for the order.

**Work done**
- Added footprints that aren't in the KiCad library:
  - ICM-42688-P (LGA-14, 3 × 2.5 mm)
  - TPS63020 (VSON-14)
  - EXLA1V0402 1.5 µH inductor, used for L301
- Routed the 2-layer board and plotted the Gerbers and drill files (`hardware/team40/gerbers/`).

| | |
|---|---|
| Size | 60 × 80 mm, 2 layers, 1.6 mm thick, 4 × M3 holes |
| Rules | 0.2 mm signal and 0.5 mm power traces, 0.18 mm clearance, 0.3 mm minimum drill |
| Layout | USB-C and microSD at the bottom, 3.5 mm jack at the top, switch and battery on the left; OLED socket above the MCU; SWD (J201), UART (J203) and BOOT0 (J202) top left |
| Checks | DRC: 0 errors and 0 unconnected; schematic parity: 0 issues |

**Follow-up:** order the boards; write an assembly guide for hand soldering.

---

## 2026-11-04 · Music preparation tool

**Objective:** analyze songs on a PC before a run, so the device only looks tempos up instead of detecting beats in real time.

**Work done** (`tools/music_prep`, Python)
- **Convert:** ffmpeg converts any audio file to 16-bit, 44.1 kHz stereo WAV. Files are named in 8.3 format (`TRK001.WAV`), so FatFs needs no long-filename support.
- **Tempo detection:**
  - Spectral-flux onset envelope (512-point FFT, 64-sample hop at 11 025 Hz).
  - Autocorrelation scored at 1–4 beat periods over 60–200 BPM, in 0.05 BPM steps.
  - A log-normal prior centred on 120 BPM chooses between half- and double-tempo.
- **Index:** writes `INDEX.CSV` with columns file, bpm, confidence, first_beat_s, duration_s and title.
- A WSOLA prototype, and unit tests using synthetic click tracks.

**Decision:** with tempo analysis done offline, the MCU's work is a table lookup plus a ±10% stretch.

---

## 2026-11-10 · Firmware project, bring-up test and assembly guide

**Objective:** start the firmware, and have a test program and an assembly aid ready before the boards arrive.

**Work done**
- Generated the CubeIDE project and added the WAV parser, `INDEX.CSV` loading, track selection and fixed-point WSOLA.
- **Bring-up test** (`bringup.c`) checks, in order: clock, battery voltage, buttons, OLED, IMU (WHO_AM_I and acceleration), SD card, index and read speed. It then plays a tone left, right and both, and plays the first song.
- **Assembly guide** (`hardware/team40/assembly_guide.html`): click a part to see where it goes, with a checklist and a check at each soldering stage.

---

## 2026-11-30 · Firmware complete and tested off-board

**Objective:** finish every firmware feature and verify it in simulation before the board works.

**Work done**
- Modules in `Core/`:
  - `imu`: ICM-42688-P driver, ±16 g, 200 Hz FIFO
  - `cadence`: the cadence detector
  - `music`, `player`, `wsola`, `audio_fx`: playback, time-stretch, volume and low-pass
  - `buttons`, `oled`, `gfx`, `ui`: controls and screen
  - `power`: battery level
  - `console`, `control`: UART commands and shared device logic
- **Cadence algorithm:**
  1. A gravity low-pass (τ = 1 s), projected onto gravity so how the device is worn doesn't matter.
  2. A band-pass from 0.7 to 5 Hz.
  3. A 4 s (800-sample) normalized autocorrelation, scanning the running range (140–210 spm) first, then walking (80–140 spm).
  4. A peak threshold of 0.30, the parabolic refinement (Eq. 7), and a check against the 2- and 3-step peaks.
  5. The median of the last 3 estimates, updated every 250 ms.
  6. The window is invalidated on clipped samples, gaps, bad data or a 300 ms timeout.
- **Timing budget:**
  - Eq. 8. Each DMA half-buffer holds 1024 frames / 44 100 Hz = **23.2 ms** of audio, so refilling it must finish within that time.
  - The unoptimized Debug build took about 75 ms per half, which is too slow. I forced -O2 on the DSP files and used the Cortex-M4's dual multiply-accumulate (SMLAD) instruction.
  - Estimated costs (instruction counts × 1.5 cycles each): WSOLA about 3 ms per hop, effects 0.84 ms, cadence 4.7 ms, screen 0.8 ms.
- **PC tests** (`firmware/team40/test`), all passing:
  - Cadence within ±1 spm on simulated running at 140–190 spm across random seeds, settling within 6 s after a step.
  - The design document's checks run through the UART commands: 150/170/190 spm within ±1 BPM, 160 → 175 spm converging within 10 s, stretch ratio staying within 0.90–1.10, and zero buffer underruns.
- **PC demo** (`firmware/team40/demo`): plays music through the laptop using the same playback code, with the arrow keys as cadence. It includes six 30 s clips by Kevin MacLeod, licensed CC BY 4.0 [13].

**Result:** all requirements that can be tested without hardware pass in simulation.

---

## 2026-12-02 · Board power and first programming

**Objectives**
- Power the assembled board.
- Program the replacement STM32.

**Observations and work**
- **Power:**
  - Inductor L301 (TPS63020) failed and took the first STM32 with it. We replaced the STM32.
  - Until L301 is replaced, the board runs from a **bench supply at 3.3 V into J201**: + to pin 7, − to pin 3. This bypasses the charger and converter.
  - Current limit: 100 mA for the first power-up, then 300 mA. Normal draw is about 30–80 mA.
- **Rework:**
  - STM32 pins 17 and 18 had a bent leg touching its neighbour.
  - There was a solder ball between pins 24 and 25.
  - Both fixed under the microscope.
- **USB DFU attempt** (BOOT0 jumper on J202, USB-C to laptop):
  - Windows reported *Device Descriptor Request Failed*.
  - USB D+/D− continuity checked good.
  - The 8 MHz crystal was suspected, but my meter only reads up to 300 kHz and the scope's 72 MHz reading was likely noise.
  - Switched to SWD instead.
- **SWD through the ST-Link on a Nucleo-F401RE:** CN2 jumpers removed, wired as in Table 1.

| Nucleo CN4 | Signal | Board J201 |
|---|---|---|
| 1 | VDD_TARGET (sense) | 8 |
| 2 | SWCLK | 6 |
| 3 | GND | 4 |
| 4 | SWDIO | 2 |
| 5 | NRST | not connected (see below) |

*Table 1. Nucleo ST-Link to board SWD wiring.*

**Debugging**
1. *No device found* → STM32 **pin 49 (SWCLK)** wasn't soldered (no continuity from J201 pin 6). Reflowed.
2. CubeIDE *error 138* and *USB comms error* → a GDB server was still running. Closing it and reconnecting the ST-Link fixed it.
3. CubeProgrammer *DEV_TARGET_HELD_UNDER_RESET* → unplugged the NRST wire and used Mode Normal with Reset mode Software.

**Result:** connected. **Device ID 0x423** (STM32F401xB/C), with blank flash (all FFFFFFFF). The target voltage reading of 0.02–0.12 V is just the sense input, and programming works anyway.

**Follow-up:** flash the bring-up test.

---

## 2026-12-03 · Bring-up: clock, buttons, SD card and audio

**Objectives**
- Run the bring-up test.
- Fix each failing block.

**1. Nothing on the first flash** (OLED dark, LED off)
- Cause: if the 8 MHz crystal doesn't start, `SystemClock_Config()` calls `Error_Handler()` **before** the LED pin is set up, so the error blink never shows.
- Fix:
  - Error_Handler now falls back to the internal 16 MHz oscillator: 16 MHz / 16 × 336 / 4 = **84 MHz** system clock and / 7 = **48 MHz** for SDIO (Eq. 9).
  - It also sets up the LED itself before blinking.
  - The test reports the clock source as `xtal` or `int`, for information only.
- Result: the board runs and reports `int`, so the crystal still isn't starting. Everything we use works on the internal oscillator.

![First bring-up run](2026-12-03_first_bringup.jpg)
*Figure 2. First results screen: "5 FAIL" (clock, vbat, btns, imu, mount).*

**2. Buttons**
- PLAY (PC0) read as pressed at power-up even when nobody touched it.
- The switch and its pull-up measured correctly (3.3 V on the switch's signal side), so the fault was in the path from the switch to STM32 pin 8.
- After rework, the button test passes. UP, DOWN, LEFT, RIGHT and PLAY all register.

**3. SD card** (Figures 3 and 4)
- I added the mount error codes to the screen.
- **`mnt3 e4`** means FatFs FR_NOT_READY with SD error 0x4 (command response timeout): the card never answered.
  - STM32 **pins 51–54** (PC10, PC11, PC12 = CLK, PD2 = CMD) were **floating**.
  - Resoldered them. The rework created new shorts, which were cleaned up.
- **`mnt1 e20`** means FR_DISK_ERR with SD error 0x20 (**RX overrun**): the card now answers, but polled reads couldn't keep up with the FIFO at 12 MHz.
  - Eq. 10. Lowered the SDIO clock: 48 MHz / (8 + 2) = **4.8 MHz**. In 4-bit mode that's about 2.4 MB/s, still far above the 176.4 kB/s audio needs.
- **Result:** `14trk 1956KB/s`. Mount, index and read all pass.

![SD mount error](2026-12-03_sd_mount_error.jpg) ![SD working](2026-12-03_sd_working.jpg)
*Figure 3 (left). `imu id 00 mnt3 e4`, with PLAY still failing. Figure 4 (right). SD card working: `14trk 1956KB/s`.*

**4. Audio (no sound).** Measured with the meter during the 3 s test tones and then a song:

| Point | Expected | Measured | Conclusion |
|---|---|---|---|
| STM32 pin 37, amp MUTE | 3.3 V | 3.3 V | OK |
| STM32 pin 35, DAC XSMT | 3.3 V | 2.6 V | Loaded: DAC in standby (see below) |
| STM32 pin 33, LRCK | 44.1 kHz | 44.1 kHz | The STM32 is outputting I2S |
| DAC pin 5, VNEG (charge pump) | −3.3 V | **+0.5 V** | Charge pump off: the DAC is in standby |
| DAC pins 20/18/17/1/8 | 3.3 / 1.8 / ok / 3.3 / 3.3 V | as expected | DAC powered |
| Continuity STM32 33 → DAC 15, 36 → DAC 14 | beep | **open** | LRCK and DIN not reaching the DAC |

*Table 2. Audio debug measurements.*

- The DAC only starts its charge pump when it sees valid I2S clocks.
- Fixes, in order:
  1. Bridges on the DAC's left-side pins.
  2. **STM32 pins 33 and 36 floating.** Reflowed.
- After the fixes: VNEG reads −3.3 V, DAC pins 6 and 7 show AC, and amp MUTE reads 3.3 V.
- **Earbuds:** the 4-contact (TRRS) earbuds were nearly silent in the 3-contact jack. Their ground ring doesn't touch the jack's sleeve, so you hear only the difference between left and right. Pulling the plug out slightly made the sound come through. **Use 3-contact headphones**, or keep the plug slightly withdrawn.
- **Volume** is low by design (Eq. 4), so the firmware volume is raised for demos.

**5. Firmware changes today**
- Build options (`FW_MODE`): 0 = follow mode with the IMU, 1 = bring-up test, 2 = follow mode with button-set cadence, 3 = full player.
- Music starts by itself in modes 0 and 2.
- Longer test tones (3 s each).
- The SDIO clock change (Eq. 10).

**Result:** with mode 2 flashed, the **full demo works on the board**. Music follows the cadence set with the buttons, stretching smoothly and switching songs at the ±10% limit.

**Follow-up:** IMU (still reads 00); battery power.

---

## 2026-12-03 · Music library on the SD card

**Objective:** give full BPM coverage with full-length songs.

**Work done**
- Downloaded **18 full-length songs** by Kevin MacLeod (incompetech.com, CC BY 4.0 [13]), spanning 84–200 BPM.
- Converted them with `music_prep` and checked every tempo with the beat detector (Table 3).
- Replaced the six 30 s clips. Copies are in `tools/music_prep/sd_card`, and the card's own files are `INDEX.CSV` and `CREDITS.TXT`.
- Read the card back and confirmed the files are byte-identical.
- Checked the new `INDEX.CSV` with the firmware's own parser:
  - All 18 tracks load.
  - Every cadence from 75 to 215 spm finds a song (with half- and double-time matching).
  - The largest gap between neighbouring tempos is 11.7 BPM, well within the ±10% stretch range.

| Note | Song | Listed BPM | Measured |
|---|---|---|---|
| Disagreed | Trouble with Tribals | 135 | 139.7 (both its 70 and 140 BPM peaks point there); 139.7 used |
| Ambiguous | The Entertainer | 184 | 184.6, but its ragtime rhythm gives a weak peak |
| Agreed | the other 16 | | within 0.1–2 BPM of the listed value, or exactly half or double it |

*Table 3. Tempo check of the new songs.*

---

## 2026-12-04 · IMU debugging

**Objective:** get the ICM-42688-P to answer. WHO_AM_I (register 0x75) should read 0x47 and reads 0x00.

**Checks that passed**
- Firmware against the datasheet [9]: register addresses, the read bit (0x80 | reg), SPI mode 0, and clock speed.
- Footprint against the datasheet: pin order counter-clockwise from the top, 4-pin edges along the 2.5 mm side, 0.5 mm pitch.
- With the IMU removed, STM32 pins 20, 21, 22 and 23 have continuity to IMU pads 12 (CS), 13 (SCK), 1 (MISO) and 14 (MOSI).
- No shorts to GND or 3.3 V.
- The 3.3 V rail is correct.
- The IMU isn't rotated 180°: a rotated chip would short SCK to its GND pin, and pin 21 doesn't beep to GND.

```
              14     13     12
             MOSI    SCK    CS
         ┌─────────────────────┐
 1 MISO  │ ●                   │ 11 GND
 2 GND   │                     │ 10 GND
 3 GND   │       U401          │  9 GND
 4 INT   │                     │  8 VDD
         └─────────────────────┘
              5      6      7
            VDDIO   GND    GND
```
*Figure 5. U401 pads, viewed from the top (pin 1 at top-left).*

**Experiments**

| # | Change | Reading | Meaning |
|---|---|---|---|
| 1 | SPI slowed from 10.5 MHz to 1.3 MHz | `id 00` | Not a signal-quality problem |
| 2 | Pull-up on MISO (PA6) | Idle 3.3 V, reads still `00` | The chip actively drives the line low during reads; not a short |
| 3 | Read 0x75, 0x4F and 0x4C (reset values 47, 06, 30) | `00 00 00` | Every register reads 0, so it isn't one bad address |
| 4 | Bit-banged I2C on the same pins, CS held high | `i2c00`, idle levels `LL` | SCL and SDA held low even with nothing driving them: something at the chip loads both lines |

*Table 4. IMU experiments.*

**Rework**
- Reflowed the original chip.
- Replaced it with a new chip, fitted twice with solder paste and hot air (pin 1 at top-left).
- All three fits gave the same result.

**Lesson:** continuity readings taken with the bench supply or the Nucleo still connected showed false shorts, because 3.3 V and GND read low through the supply. **Unplug everything before beep tests.**

**Conclusion:**
- The board, the firmware and the power are all verified. The chip responds on the bus but returns zeros, and loads the lines in I2C.
- Two different chips failed identically, so the fault is at the **chip level**: either joints under the leadless LGA package that can't be inspected without X-ray, or **damaged or non-genuine parts**.

**Follow-up:** fit an ICM-42688-P from an authorized distributor (Digi-Key or Mouser). In the meantime, test the cadence path with recorded data (next entry).

---

## 2026-12-04 · Recorded IMU data and replay mode

**Objectives**
- Check the cadence algorithm on real motion data.
- Run the whole system on the board without the IMU.

**Data:** iPhone 16 Pro with the Sensor Logger app [11], recorded 2026-12-04 at 03:47.
- `AccelerometerUncalibrated.csv` (gravity included, in g)
- 16 564 samples at **100.5 Hz** over **164.8 s**
- The cadence steps from **120 to 190 spm in stages of 10**, about 20 s each, visible in the spectrum.
- Saved in `tools/imu_data/phone_run/`.

**Method** (`firmware/team40/demo/cadence_demo.c`)
- Resample to 200 Hz.
- Round to the IMU's scale (±16 g, 2048 counts per g) and run through the **same `cadence.c`** as the board.
- Compare with an independent check: the strongest frequency of |a| in an 8 s window, scanned from 60 to 220 per minute.

**Results**
- Valid on **97%** of updates.
- Matches each stage **within about 1–2 spm**, leading the 8 s reference slightly at step changes because its window is shorter.

| Block (s) | 10–20 | 30–40 | 50–60 | 70–80 | 90–100 | 110–120 | 130–140 | 150–160 |
|---|---|---|---|---|---|---|---|---|
| Firmware (spm) | 120.1 | 129.6 | 140.2 | 149.8 | 160.2 | 170.2 | 179.2 | 189.6 |
| Reference (spm) | 120.2 | 130.0 | 139.8 | 150.2 | 160.0 | 170.2 | 180.0 | 189.8 |

*Table 5. Median cadence per 10 s block during steady stages.*

![Cadence on recorded data](2026-12-04_cadence_phone_run.png)
*Figure 6. Firmware cadence (blue) against the independent check (orange).*

**Bug found:** the first two readings after power-up were wrong (171 and 156 spm with a true value of 120). The gravity estimate starts from a single sample and takes about 1 s to settle.
- **Fix:** after a reset, wait an extra 1.5 s before the first estimate. The first reading now appears at about 5.5 s.
- I moved the PC test checks to start at 6 s.

**Replay mode (`FW_MODE 4`)**
- `cadence_demo --bin` writes `IMU.BIN`: 200 Hz samples as little-endian int16 x, y, z, **6 bytes per sample, 197 718 bytes**.
- The board reads it from the SD card in place of the IMU:
  - Eq. 11. 200 samples/s × 6 B = **1.2 kB/s**. That's under 1% of the card bandwidth the audio leaves free.
  - It needs two open files (song and recording); FatFs is set to allow 2.
- **Controls:**
  - PLAY pauses and resumes the music and the recording, in place.
  - Hold PLAY switches to manual cadence at the current value, rounded (e.g. 158). LEFT/RIGHT then step to the next multiple of 10.
  - Hold PLAY again returns to the recording from the start.
- PC tests:
  - 170 spm replayed from a fake SD card.
  - Looping at the end of the file.
  - A pulled card handled cleanly.
  - The whole control sequence (pause, resume, 158 → 160 → 170 → 160, back to the recording).
- `IMU.BIN` is on the card.

---

## 2026-12-04 · Battery power and battery measurement

**Objectives**
- Run from the battery.
- Show the battery percentage.

**Work done**
- The TPS63020 can't run with L301 damaged. Instead: **LiPo → breadboard 3.3 V regulator (with an on/off switch) → board 3.3 V**. The board runs.
- **Battery measurement design:** VSYS → R305/R306 (100 kΩ each) → PA0 (ADC). The firmware doubles the reading and converts it to a percentage with a LiPo curve.
- **Test:** battery + → **1 kΩ** → TP303 (VSYS).

| Point | Measured |
|---|---|
| Battery + to GND | 3.9 V |
| TP303 with 1 kΩ in series | **2.2 V** |

*Table 6. Battery-to-VSYS test.*

- Eq. 12. Current into VSYS = (3.9 − 2.2) V / 1 kΩ = **1.7 mA**. The divider alone takes 3.9 V / 200 kΩ ≈ 0.02 mA, so the rest goes into U302 (TPS63020), which also sits on VSYS.
- **Decision:**
  - **Don't drive VSYS directly.** If L301 is shorted, the converter could pass battery voltage (up to 4.2 V) onto the 3.3 V rail. The STM32's absolute maximum is 4.0 V, and that's likely how the first STM32 failed.
  - A 100 kΩ resistor into VSYS was also rejected: VSYS would sit near the converter's turn-on voltage and the reading would jump around.
- **Plan:** battery + → **100 kΩ** → the R305/R306 junction (VBAT_SENSE). That node only has the two resistors, C303 and the STM32 pin.
  - Eq. 13. With R305 and R306 in parallel (≈ 50 kΩ to about 0 V): V_sense = V_bat × 50 / (100 + 50) = **V_bat / 3**.
  - The firmware's divider ratio changes from 2 to 3.

```mermaid
flowchart LR
    B[LiPo +] --> REG[Breadboard 3.3 V regulator + switch] --> J[J201 pin 7: +3.3V]
    B --> R[100 kΩ] --> S[VBAT_SENSE: R305/R306 junction] --> A[PA0 ADC]
```
*Figure 7. Battery power and the planned battery-sense wiring.*

**Follow-up:** wire the sense point, update the firmware ratio, and check the reading against the meter to within 50 mV.

---

## 2026-12-09 · Final verification

> Covers the verification done for the final report, Dec 5–9. Power and audio measurements were taken with the team; the firmware checks are mine.

**Objective:** record final results against the requirements and verification table.

**Power**
- The board ran from an **LM3940IT** linear regulator on a breadboard (0.47 µF input, 47 µF output, on/off switch), feeding J201 pin 7 (+3.3 V) and pin 3 (GND).
- As the battery discharged from 4.1 V to 3.8 V, the rail read **3.24–3.31 V**, inside 3.135–3.465 V.
- Shutdown measured at **3.312 V** (requirement 3.30 ± 0.05 V).
- Played music in Follow mode on recorded data for **2 h 40 min** from a full charge (requirement ≥ 2 h).
- TPS63020 re-check: 3–4 mA input current and **12 mV** output at 3.7 V in. The path through L301 read megohms, not under 1 Ω, after more than five resolders, so the fault is somewhere in that path, not necessarily the inductor itself.

**Firmware (mine)**
- Simulated step from 160 to 175 spm: tempo within ±1 BPM of 175 in **under 4 s** (requirement ≤ 10 s).
- Stretch ratio never logged outside 0.90–1.10; songs switched at the limit.
- Buffer-underrun counter stayed at **0** over 10 min of playback.

**Audio and controls**
- Output **60.4 mV RMS** into 32 Ω at full volume (limit 150 mV RMS); DC offset **3.375 mV** (limit ±5 mV).
- Test tones from 20 Hz to 20 kHz stayed within ±1 dB of 1 kHz.
- OLED and all five buttons worked on battery alone; pull-up current at most 0.34 mA (limit 0.36 mA).

---

## 2026-12-10 · Project status and unresolved issues

**Objective:** close out the open follow-ups from earlier entries.

**Resolved or worked around**
- Crystal: runs on the internal oscillator at 84 MHz (Eq. 9).
- SD card and audio: working after reflows and the 4.8 MHz SDIO clock (Eq. 10).
- No working IMU: cadence code verified on recorded phone data (Table 5) and replay mode (`FW_MODE 4`).
- No working converter: board runs from the LM3940IT regulator.

**Unresolved**
- **IMU:** every ICM-42688-P we fitted reads 0x00 from all registers. I first concluded it was a chip-level fault (2026-12-04); after more replacement parts behaved the same way, a board-level cause can't be ruled out either. The ±1 spm requirement was only verified on recorded data, never on a runner.
- **TPS63020 / L301:** the fault in that path was never found, so the onboard power subsystem is unverified.
- **Onboard charger:** not tested. It shares the battery node with the faulty converter, so the cell was not charged through it, following the course battery safety guidelines [8].
- **Battery percentage:** the 100 kΩ sense wiring and the divider ratio change from 2 to 3 (Eq. 13) were not completed, so the screen still shows `--%`.
- **Regulator range:** the LM3940IT needs its input above 3.3 V plus its dropout, so it can't use the bottom of the battery's 3.0–4.2 V range.

**Next steps (if the project continued):** an ICM-42688-P from Digi-Key or Mouser, finding the fault in the L301/TPS63020 path, then the battery-sense rework.

---

## References

1. R. W. Anderson et al., "What is the effect of changing running step rate on injury, performance and biomechanics? A systematic review and meta-analysis," *Sports Medicine – Open*, vol. 8, no. 1, 2022.
2. E. Van Dyck et al., "The power of auditory-motor synchronization in sports: Enhancing running performance by coupling cadence with the right beats," *PLOS ONE*, vol. 8, no. 8, 2013.
3. IEEE, "IEEE Code of Ethics," IEEE Policies §7.8, 2020.
4. EN 50332-1, *Sound system equipment – Headphones and earphones associated with portable audio equipment – Maximum sound pressure level measurement methodology*.
5. IEC 62133-2, *Safety requirements for portable sealed secondary lithium cells*.
6. USB Implementers Forum, *USB Type-C Cable and Connector Specification*.
7. IPC-2221, *Generic Standard on Printed Board Design*.
8. ECE 445, "General Battery Safety," University of Illinois Urbana-Champaign.
9. TDK InvenSense, *ICM-42688-P Datasheet*, DS-000347.
10. Texas Instruments datasheets: *PCM510xA* (DAC), *TPA6138A2* (SLOS704), *TPS63020*; Microchip *MCP73831*; STMicroelectronics *STM32F401xB/C* datasheet and RM0368 reference manual.
11. K. T. H. Choi, *Sensor Logger* (iOS app), used to record the phone accelerometer data.
12. W. Verhelst and M. Roelands, "An overlap-add technique based on waveform similarity (WSOLA) for high quality time-scale modification of speech," *Proc. IEEE ICASSP*, 1993.
13. K. MacLeod, music from incompetech.com, licensed under CC BY 4.0. Track list in `tools/music_prep/sd_card/CREDITS.txt`.
