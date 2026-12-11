# Alan Wan – ECE 445 Notebook (Team 40)

Variable Speed Running Music Device. Team: Nithin Boopalan, Weston Heard, Alan Wan. TA: Jianchong Chen.

## 10/7 – Project idea, parts and schematic

Covers 10/7–10/8.

Project idea: a running music player that matches songs to the runner's cadence (steps per minute). Higher step rate lowers loads on the ankle, knee and hip to reduce injury, and runners keep a steadier cadence when the beat is able to match their steps.

The device clips to the waistband and an IMU measures cadence. Two modes:
- Follow mode: pick a song near the cadence and time-stretch it to match (WSOLA [3], pitch unchanged).
- Target mode: hold a set tempo and low-pass the music when the runner drifts off pace.

Requirements:
- Cadence within ±1 spm from 140 to 190 spm.
- Tempo within ±1 BPM of the cadence (or half/double), settling within 10 s after a 15 spm change.
- At least 2 h on battery.

Work done:
- Made the repo with the design doc, PCB checklists and the STM32F401RB pinout.
- Made the CubeMX project (`firmware/team40/team40.ioc`) and fixed the clock setup so I2S is 44.1 kHz.
- Drew the KiCad schematic in six sheets: MCU, Power, Motion, Storage, Audio, UI. Ref designators follow the sheet number (R3xx = Power).

Parts, from the datasheets [1]:
- STM32F401RBT6 at 84 MHz: FPU/DSP for cadence and time-stretch, has SDIO and I2S.
- ICM-42688-P IMU on SPI at 200 Hz, with a FIFO so samples can be read in batches.
- microSD over 4-bit SDIO, songs stored as WAV so no decoder is needed.
- PCM5102A DAC into a TPA6138A2 headphone amp, gain set by two resistors.
- TPS63020 buck-boost for 3.3 V, since the cell goes 4.2 V to 3.0 V and crosses 3.3 V.
- Ferrite-filtered rail for the audio parts.

Calculations:
- 3.3 V feedback divider (TPS63020 datasheet [1]): R1/R2 = V_OUT/V_FB − 1 = 3.3/0.5 − 1 = 5.6. R2 = 100 kΩ, R1 = 560 kΩ → V_OUT = 0.5 × (1 + 560/100) = 3.30 V.
- Battery current, 102 mA typical load × 1.5 margin, 90% efficiency, 3.7 V avg: I_BAT = (3.3 × 0.102 × 1.5) / (0.9 × 3.7) = 152 mA.
- Run time using 75% of 1200 mAh: t = 900 mAh / 152 mA = 5.9 h (need ≥ 2 h).
- Volume cap: |G| = R_F/R_IN = 2.2 kΩ / 33 kΩ = 0.067, so V_out,max = 2.1 V × 0.067 = 140 mV RMS (EN 50332 limit is 150 mV [2]).
- OLED chunk time: (1 + 1 + 32 bytes) × 9 bits / 400 kHz = 0.765 ms.
- Cadence from autocorrelation lag k: cadence = 60 × f_s / k. At 200 Hz, 190 spm is k = 63.16. Integer lags only give 190.5 or 187.5, so up to 1.5 spm error.
- Parabolic peak refinement: δ = 0.5 × (r[k−1] − r[k+1]) / (r[k−1] − 2r[k] + r[k+1]). Design doc tolerance analysis (§2.8) gives 0.036 spm worst case after this.

Next: PCB layout.

## 10/15 – PCB layout and Gerbers

Made footprints that weren't in the KiCad library: ICM-42688-P (LGA-14, 3 × 2.5 mm), TPS63020 (VSON-14), and the EXLA1V0402 1.5 µH inductor for L301. Routed the 2-layer board and plotted Gerbers + drill files (`hardware/team40/gerbers/`).

| | |
|---|---|
| Size | 60 × 80 mm, 2 layers, 1.6 mm, 4 × M3 holes |
| Rules | 0.2 mm signal / 0.5 mm power traces, 0.18 mm clearance, 0.3 mm min drill |
| Layout | USB-C and microSD bottom, 3.5 mm jack top, switch and battery left; OLED socket above the MCU; SWD (J201), UART (J203), BOOT0 (J202) top left |
| Checks | DRC 0 errors, 0 unconnected; schematic parity 0 issues |

Next: order boards, write an assembly guide for hand soldering.

## 11/4 – Music preparation tool

Covers 10/16–11/4, building the music prep tool.

Goal: analyze songs on the PC ahead of time so the device only has to look tempos up.

`tools/music_prep` (Python):
- ffmpeg converts to 16-bit 44.1 kHz stereo WAV, named 8.3 style (`TRK001.WAV`) so FatFs doesn't need long filenames.
- Tempo: spectral-flux onset envelope (512-pt FFT, 64-sample hop at 11 025 Hz), autocorrelation scored at 1–4 beat periods over 60–200 BPM in 0.05 BPM steps, and a log-normal prior around 120 BPM to pick between half/double tempo.
- Writes `INDEX.CSV`: file, bpm, confidence, first_beat_s, duration_s, title.
- WSOLA prototype based on Verhelst and Roelands [3], plus unit tests with synthetic click tracks.

## 11/10 – Firmware project, bring-up test and assembly guide

Generated the CubeIDE project. Added WAV parsing, `INDEX.CSV` loading, track selection and fixed-point WSOLA.

Wrote `bringup.c` to test the board in order: clock, battery voltage, buttons, OLED, IMU (WHO_AM_I + accel), SD card, index, read speed, then test tones L/R/both and the first song.

Made `hardware/team40/assembly_guide.html` – click a part to see where it goes, with a checklist per soldering stage.

## 11/30 – Firmware done and tested on PC

Covers 11/11–11/30, writing and testing the firmware on PC.

Goal: finish all firmware features and test them on the PC before the board works.

Modules in `Core/`: imu, cadence, music, player, wsola, audio_fx, buttons, oled, gfx, ui, power, console, control.

Cadence: low-pass to find gravity (τ = 1 s) and project onto it, band-pass 0.7–5 Hz, then a 4 s normalized autocorrelation that scans the running range 140–210 spm first and then walking 80–140 spm. Take the peak if it's above 0.30, refine it with a parabola, check the 2- and 3-step peaks, then use the median of the last 3 estimates, updated every 250 ms. Window gets thrown out on clipping, gaps or a 300 ms timeout.

Timing:
- DMA half-buffer = 1024 frames / 44 100 Hz = 23.2 ms, so each refill has to finish in that.
- Rough time estimate (instr count × 1.5 cycles): WSOLA ~3 ms/hop, effects 0.84 ms, cadence 4.7 ms, screen 0.8 ms.

PC tests (`firmware/team40/test`), all pass:
- Cadence within ±1 spm on simulated running 140–190 spm, random seeds, settles within 6 s after a step.
- Design doc checks over UART commands: 150/170/190 spm within ±1 BPM, 160 → 175 converges within 10 s, stretch stays 0.90–1.10, 0 underruns.

PC demo (`firmware/team40/demo`): same playback code through the laptop speakers, arrow keys set cadence. Uses six 30 s Kevin MacLeod clips [4].

## 12/2 – Board power and first programming

Power:
- L301 (TPS63020 inductor) failed and took out the first STM32. Replaced the STM32.
- Until L301 is fixed, running from the bench supply at 3.3 V into J201 (+ pin 7, − pin 3), skipping the charger and converter.
- Current limit 100 mA for first power-up, then 300 mA. Normal draw ~30–80 mA.

Rework:
- STM32 pins 17/18 had a bent leg touching the next pin.
- Solder ball between pins 24 and 25.
- Fixed both under the microscope.

USB DFU (BOOT0 jumper on J202, USB-C to laptop): Windows gave "Device Descriptor Request Failed". D+/D− continuity was fine. Thought it might be the 8 MHz crystal but my meter only goes to 300 kHz and the scope reading (72 MHz) was probably noise. Went to SWD instead.

SWD with the ST-Link on a Nucleo-F401RE, CN2 jumpers off, wired like this:

| Nucleo CN4 | Signal | Board J201 |
|---|---|---|
| 1 | VDD_TARGET (sense) | 8 |
| 2 | SWCLK | 6 |
| 3 | GND | 4 |
| 4 | SWDIO | 2 |
| 5 | NRST | not connected (see below) |

Debugging:
1. "No device found" → pin 49 (SWCLK) not soldered, no continuity from J201 pin 6. Reflowed.
2. CubeIDE error 138 / USB comms error → old GDB server still running. Closed it and replugged the ST-Link.
3. CubeProgrammer DEV_TARGET_HELD_UNDER_RESET → unplugged NRST, used Mode Normal, Reset mode Software.

Connected. Device ID 0x423 (STM32F401xB/C), flash blank (all FFFFFFFF). Target voltage reads 0.02–0.12 V but programming works anyway.

Next: flash the bring-up test.

## 12/3 – Bring-up: clock, buttons, SD card and audio

1. Nothing on first flash (OLED dark, LED off)
- If the 8 MHz crystal doesn't start, `SystemClock_Config()` calls `Error_Handler()` before the LED pin is set up, so no error blink.
- Changed Error_Handler to fall back to the internal 16 MHz oscillator: 16 MHz / 16 × 336 / 4 = 84 MHz system clock, / 7 = 48 MHz for SDIO. It also sets up the LED itself now.
- Test shows clock source as `xtal` or `int`.
- Board runs and shows `int`, so the crystal still isn't starting.

![First bring-up run](2026-12-03_first_bringup.jpg)
*First results screen: "5 FAIL" (clock, vbat, btns, imu, mount).*

2. Buttons
- PLAY (PC0) read pressed at power-up with nobody touching it.
- Switch and pull-up measured fine (3.3 V on the signal side), so the problem was between the switch and STM32 pin 8.
- Reworked. All five buttons register now.

3. SD card
- Added the mount error codes to the screen.
- `mnt3 e4` = FR_NOT_READY, SD error 0x4 (command response timeout), card never answered.
  - Pins 51–54 (PC10, PC11, PC12 = CLK, PD2 = CMD) were floating. Resoldered, then cleaned up new shorts from the rework.
- `mnt1 e20` = FR_DISK_ERR, SD error 0x20 (RX overrun). Card answers now but polled reads can't keep up at 12 MHz.
  - Lowered SDIO clock: 48 MHz / (8 + 2) = 4.8 MHz, about 2.4 MB/s in 4-bit mode (audio needs 176.4 kB/s).
- Got `14trk 1956KB/s`. Mount, index and read pass.

![SD mount error](2026-12-03_sd_mount_error.jpg) ![SD working](2026-12-03_sd_working.jpg)
*Left: `imu id 00 mnt3 e4`, PLAY still failing. Right: SD card working, `14trk 1956KB/s`.*

4. Audio (no sound). Measured during the 3 s test tones and then a song:

| Point | Expected | Measured | Notes |
|---|---|---|---|
| STM32 pin 37, amp MUTE | 3.3 V | 3.3 V | ok |
| STM32 pin 35, DAC XSMT | 3.3 V | 2.6 V | loaded, DAC in standby |
| STM32 pin 33, LRCK | 44.1 kHz | 44.1 kHz | STM32 is sending I2S |
| DAC pin 5, VNEG (charge pump) | −3.3 V | +0.5 V | charge pump off |
| DAC pins 20/18/17/1/8 | 3.3 / 1.8 / ok / 3.3 / 3.3 V | as expected | DAC powered |
| Continuity STM32 33 → DAC 15, 36 → DAC 14 | beep | open | LRCK and DIN not connected |

- DAC only turns on its charge pump when it sees valid I2S clocks.
- Fixed bridges on the DAC's left-side pins, then reflowed STM32 pins 33 and 36 (floating).
- After: VNEG −3.3 V, AC on DAC pins 6/7, amp MUTE 3.3 V.
- My TRRS earbuds were almost silent in the TRS jack, but worked with the plug pulled out a bit. Switched to 3-contact headphones.
- Volume is low because of the low amp gain, turned firmware volume up for demos.

5. Firmware changes
- `FW_MODE`: 0 = follow mode with IMU, 1 = bring-up test, 2 = follow mode with button cadence, 3 = full player.
- Music auto-starts in modes 0 and 2.
- Test tones 3 s each.
- SDIO clock change.

Flashed mode 2 and the full demo works on the board: music follows the button cadence, stretches smoothly and switches songs at the ±10% limit.

Next: IMU (still reads 00), battery power.

## 12/3 – Music library on the SD card

Goal: cover the whole BPM range with full-length songs.

- Downloaded 18 full-length Kevin MacLeod songs [4], 84–200 BPM.
- Ran them through `music_prep` and checked each tempo.
- Replaced the six 30 s clips. Copies in `tools/music_prep/sd_card`; card also has `INDEX.CSV` and `CREDITS.TXT`.
- Read the card back, files byte-identical.
- Loaded `INDEX.CSV` with the firmware parser: all 18 load, every cadence 75–215 spm finds a song (with half/double), biggest gap between tempos is 11.7 BPM.

| Note | Song | Listed BPM | Measured |
|---|---|---|---|
| Disagreed | Trouble with Tribals | 135 | 139.7 (70 and 140 BPM peaks both point there); used 139.7 |
| Ambiguous | The Entertainer | 184 | 184.6, weak peak because of the ragtime rhythm |
| Agreed | other 16 | | within 0.1–2 BPM of listed, or exactly half/double |

## 12/4 – IMU debugging

Goal: get the ICM-42688-P to respond. WHO_AM_I (0x75) should be 0x47, reads 0x00.

Checked and OK:
- Firmware vs datasheet [1]: register addresses, read bit (0x80 | reg), SPI mode 0, clock speed.
- Footprint vs datasheet: pin order counter-clockwise from top, 4-pin edges on the 2.5 mm side, 0.5 mm pitch.
- IMU removed: STM32 pins 20, 21, 22, 23 beep to IMU pads 12 (CS), 13 (SCK), 1 (MISO), 14 (MOSI).
- No shorts to GND or 3.3 V. 3.3 V rail correct.
- Checked the IMU was installed correctly, not rotated 180°: rotated would short SCK to a GND pin, and pin 21 doesn't beep to GND.

Experiments:

| # | Change | Reading | Notes |
|---|---|---|---|
| 1 | SPI 10.5 MHz → 1.3 MHz | `id 00` | not signal quality |
| 2 | Pull-up on MISO (PA6) | idle 3.3 V, still `00` | chip drives it low on reads |
| 3 | Read 0x75, 0x4F, 0x4C (reset 47, 06, 30) | `00 00 00` | all registers 0 |
| 4 | Bit-banged I2C on same pins, CS high | `i2c00`, idle `LL` | SCL/SDA held low at the chip |

Rework: reflowed the original chip and swapped in a new one. Got the same result each time.

Got false shorts on beep tests with the bench supply / Nucleo still plugged in. Have to unplug everything first.

Since the two chips failed in similar ways, there may be issues with the batch or joints the IMU sits on that we cannot see.

Next: order an ICM-42688-P from Digi-Key or Mouser. For now test cadence with recorded data.

## 12/4 – Recorded IMU data and replay mode

Goal: test the cadence code on real motion data, and run the full system on the board without the IMU.

Data: recorded on my iPhone 16 Pro with the Sensor Logger app.
- `AccelerometerUncalibrated.csv` (includes gravity, in g)
- 16 564 samples at 100.5 Hz, 164.8 s
- Cadence goes 120 → 190 spm in steps of 10, ~20 s each
- Saved in `tools/imu_data/phone_run/`

Method (`firmware/team40/demo/cadence_demo.c`): resample to 200 Hz, round to the IMU scale (±16 g, 2048 counts/g), run through the same `cadence.c` as the board. Compared against the strongest frequency of |a| in an 8 s window (60–220 per min).

Valid on 97% of updates, within about 1–2 spm of each stage. Firmware leads the reference a bit at step changes since its window is shorter.

Median cadence per 10 s block during steady stages:

| Block (s) | 10–20 | 30–40 | 50–60 | 70–80 | 90–100 | 110–120 | 130–140 | 150–160 |
|---|---|---|---|---|---|---|---|---|
| Firmware (spm) | 120.1 | 129.6 | 140.2 | 149.8 | 160.2 | 170.2 | 179.2 | 189.6 |
| Reference (spm) | 120.2 | 130.0 | 139.8 | 150.2 | 160.0 | 170.2 | 180.0 | 189.8 |

![Cadence on recorded data](2026-12-04_cadence_phone_run.png)
*Firmware cadence (blue) vs the 8 s reference (orange).*

Bug: first two readings after power-up were wrong (171 and 156 spm, should be 120). Gravity estimate starts from one sample and needs ~1 s to settle. Added an extra 1.5 s wait after reset, first reading now at ~5.5 s. Moved the PC test checks to start at 6 s.

Replay mode (`FW_MODE 4`):
- `cadence_demo --bin` writes `IMU.BIN`: 200 Hz int16 x, y, z little-endian, 6 bytes/sample, 197 718 bytes.
- Board reads it off the SD card instead of the IMU. 200 samples/s × 6 B = 1.2 kB/s.
- Needs two open files (song + recording), set FatFs to 2.
- Controls: PLAY pauses/resumes music and recording. Hold PLAY → manual cadence at the current value rounded (e.g. 158), LEFT/RIGHT step to the next multiple of 10. Hold PLAY again → back to the recording from the start.
- PC tests: 170 spm from a fake SD card, looping at end of file, card pulled, and the full control sequence (pause, resume, 158 → 160 → 170 → 160, back to recording).
- `IMU.BIN` copied to the card.

## 12/4 – Battery power and battery measurement

TPS63020 can't run with L301 damaged, so: LiPo → breadboard 3.3 V regulator (with on/off switch) → board 3.3 V. Board runs.

Battery measurement: VSYS → R305/R306 (100 kΩ each) → PA0 (ADC). Firmware doubles the reading and converts to % with a LiPo curve.

Test: battery + → 1 kΩ → TP303 (VSYS).

| Point | Measured |
|---|---|
| Battery + to GND | 3.9 V |
| TP303 with 1 kΩ in series | 2.2 V |

- Current into VSYS = (3.9 − 2.2) V / 1 kΩ = 1.7 mA. Divider alone is 3.9 V / 200 kΩ ≈ 0.02 mA, so the rest is going into U302 (TPS63020), which is also on VSYS.
- Not driving VSYS directly: if L301 is shorted the converter could put up to 4.2 V on the 3.3 V rail (STM32 abs max 4.0 V). Probably what killed the first STM32.
- 100 kΩ into VSYS doesn't work either, VSYS would sit near the converter turn-on voltage and the reading would jump.
- Plan: battery + → 100 kΩ → R305/R306 junction (VBAT_SENSE). Only the two resistors, C303 and the STM32 pin are on that node.
  - R305 ∥ R306 ≈ 50 kΩ: V_sense = V_bat × 50 / (100 + 50) = V_bat / 3.
  - Change firmware divider ratio from 2 to 3.

Next: wire the sense point, change the ratio, check against the meter (within 50 mV).

## 12/9 – Final verification

Dec 5–9, for the final report. Power and audio measurements done with the team, firmware checks were mine.

Power:
- Ran from an LM3940IT on a breadboard (0.47 µF in, 47 µF out, on/off switch) into J201 pin 7 (+3.3 V) and pin 3 (GND).
- Battery 4.1 → 3.8 V, rail stayed 3.24–3.31 V (spec 3.135–3.465 V).
- Shutdown at 3.312 V (spec 3.30 ± 0.05 V).
- 2 h 40 min of music in follow mode on recorded data from a full charge (spec ≥ 2 h).
- Rechecked TPS63020: 3–4 mA in, 12 mV out at 3.7 V in. L301 path reads megohms instead of < 1 Ω even after 5+ resolders, so the fault is somewhere in that path, not necessarily the inductor.

Firmware:
- Simulated 160 → 175 spm step: tempo within ±1 BPM of 175 in under 4 s (spec ≤ 10 s).
- Stretch ratio never outside 0.90–1.10, songs switched at the limit.
- Underrun counter stayed 0 over 10 min.

Audio and controls:
- 60.4 mV RMS into 32 Ω at full volume (limit 150 mV), DC offset 3.375 mV (limit ±5 mV).
- 20 Hz–20 kHz tones within ±1 dB of 1 kHz.
- OLED and all 5 buttons work on battery, pull-up current ≤ 0.34 mA (limit 0.36 mA).

## 12/10 – Project status and unresolved issues

Worked around:
- Crystal: running on the internal oscillator at 84 MHz.
- SD and audio: working after reflows and the 4.8 MHz SDIO clock.
- IMU: cadence tested on recorded phone data and replay mode (`FW_MODE 4`).
- Converter: running from the LM3940IT.

Still not resolved:
- IMU: every ICM-42688-P we fitted reads 0x00 from all registers. Cadence (spm) was only checked on recorded IMU data and not the actual on-board IMU.
- TPS63020 / L301: never found the fault, onboard power is unverified.
- Charger: not tested. It shares the battery node with the bad converter so we didn't charge through it (course battery safety guidelines).
- Battery %: never did the 100 kΩ sense wiring or the 2 → 3 ratio change, screen still shows `--%`.

If we kept going: IMU from Digi-Key/Mouser, find the L301/TPS63020 fault, then the battery sense rework.

## References

1. Part datasheets: TDK InvenSense ICM-42688-P (DS-000347); Texas Instruments PCM510xA, TPA6138A2, TPS63020; Microchip MCP73831; STMicroelectronics STM32F401xB/C and RM0368 reference manual.
2. EN 50332-1, headphone and earphone maximum sound pressure level measurement.
3. W. Verhelst and M. Roelands, "An overlap-add technique based on waveform similarity (WSOLA) for high quality time-scale modification of speech," Proc. IEEE ICASSP, 1993.
4. K. MacLeod, music from incompetech.com, CC BY 4.0. Track list in `tools/music_prep/sd_card/CREDITS.txt`.
