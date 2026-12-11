# Engineering notebook · Variable Speed Running Music Device

**Nithin Boopalan (nithinb2)** · UIUC · ECE 445, Fall 2026 · Team 40  
**Teammates:** Weston Heard and Alan Wan · **TA:** Jianchong Chen

| Date | Entry |
|---|---|
| 9/16 | Proposal and system diagram |
| 9/28–10/26 | Requirements, work split and planned tests |
| 10/7 | Schematic revisions |
| 10/15 | PCB fab output and interface map |
| 11/3 | Enclosure stack and PCB placement |
| 11/10–11/11 | Port fit and compact revision |
| 11/30 | Firmware baseline and integration test plan |
| 12/1 | Regulator bring-up and rail short |
| 12/2 | Header fix, resistance recheck and crystal order |
| 12/2–12/3 | Clip, guided buttons and wire access |
| 12/4 | Scope photos |
| 12/6–12/7 | Motion replay, final verification and presentation |
| 12/7 | Reproducing the firmware tests on my laptop |

## 9/16 – Proposal and system diagram

Goal: music that follows a runner's stride, with no phone needed during the run.

Concept: a motion sensor on the waistband, plus songs on a removable card.

- **Follow mode:** the runner sets the pace and the music follows.
- **Target mode:** the runner picks a cadence and hears feedback when they drift off it.
- **What we sense:** step rate (SPM). Speed over ground would also need stride length.

I revised the system drawing three times:

1. Regulator output feeds one common 3.3 V node.
2. The separate audio supply branch is shown.
3. I removed the extra green STM32 → SD line, so the socket has a single power feed.

The original concept used SPI for the SD card; the routed PCB uses 4-bit SDIO. Figure 1 is my redraw from the board files.

```mermaid
flowchart TD
  B["LiPo and switch"] --> R["TPS63020"]
  R --> D["3.3 V digital"]
  D --> M["STM32F401"]
  D --> S["microSD"]
  D --> I["Hip IMU"]
  D --> F["Ferrite bead and capacitors"]
  F --> A["DAC and headphone amplifier"]
  I -->|SPI| M
  S <-->|SDIO| M
  M -->|I²S| A
  A --> J["3.5 mm jack"]
```

**Figure 1.** Power and signal paths. The ferrite bead branches off the regulated supply. OLED and buttons are covered in the 10/15 entry.


## 9/28–10/26 – Requirements and work split

Goal: turn "music that follows the runner" into measurable requirements and split up the work.

Roles: I took integration, Weston took hardware and Alan took firmware.

My planned schedule:

- 9/28: OLED, buttons, SD format, WAV selection
- 10/5: procurement, dev-board playback
- 10/12: BPM analysis, UI drivers
- 10/19: BPM index, enclosure
- 10/26: port SD, controls and display to the PCB

These were plans. The later entries give dates backed by actual files and measurements.

| Requirement | How we planned to test it |
|---|---|
| Cadence within ±1 SPM across 140–190 SPM | Compare reported cadence with known step timing at steady stages. After a step of ≥15 SPM, time how long it takes to stay within ±1 SPM. Motion subsystem target ≤6 s. |
| Audio within ±1 BPM of cadence (or half/double) | Command 150, 170 and 190 SPM and compare output beats. For a 160→175 SPM step, time how long it takes to reach tolerance. System target ≤10 s. |
| ≥2 h standalone playback | Start fully charged, disconnect everything, time continuous playback. Log start/end time, why it stopped, and the regulator setup. |
| Controls and bounded audio output | Use all five switches and the OLED with the lid on. Into 32 Ω, check max RMS output, response relative to 1 kHz, and idle DC offset. |

Cadence math: if one step spans *k* samples at sample rate *fₛ*, then **cadence = 60 fₛ/k**. At 200 Hz, lags 63 and 64 give 190.48 and 187.50 SPM, so rounding to a whole lag can miss ±1 SPM. Because of that, we interpolate the autocorrelation peak between samples. The window is 4 s (800 samples). The search starts in the running band so the estimator doesn't lock onto half-rate gait. [Design doc §§1.3, 2.3, tolerance analysis](evidence/design-document.txt)

## 10/7 – Schematic revisions

Goal: make the board programmable and debuggable after assembly, and settle part and signal questions before layout.

Changes:

- 6th tactile switch for MCU reset, alongside the 5 user buttons
- 2×5 SWD socket, 1×3 UART header, BOOT0 jumper, 1×4 OLED socket
- 10 kΩ pull-down to set the default PB2/BOOT1 state
- Audio link relabeled as I²S
- Charge-status LED with a 1 kΩ resistor
- New ICM-42688-P symbol (it was missing)
- 1.5 µH inductor: Coilcraft XFL4020-152ME → Eaton EXLA1V0402-1R5-R. Same value, but a new footprint. That hidden-pad joint caused trouble at bring-up (see 12/1).


## 10/15 – PCB fab output

Goal: lock connector locations, route all six subsystems, and keep the layout I used to design the case.

- Front copper Gerber timestamp: 10/15, 01:48 CDT. The 12/1 handoff cites a matching board/Gerber timestamp of 11/3, so I'm keeping both dates.
- Board: 60 × 80 × 1.6 mm, 2 layers, ground pour on both sides, 4 mounting holes.
- 0 DRC errors, 0 unconnected items, 0 schematic-parity issues. That proves the design files agree with each other, not that the solder joints are good.

| Interface | Signals | Why it matters |
|---|---|---|
| Motion | SPI1 on PA5/PA6/PA7, CS PA4, INT PA1 | Sensor traffic can be checked separately from the cadence math. |
| Storage | SDIO D0–D3 on PC8–PC11, CLK PC12, CMD PD2 | 4-bit card link streams WAVs while the IMU has SPI1. |
| Audio | I²S2 on PB12/PB13/PB15 → PCM5102A → TPA6138A2 | DAC makes the analog audio; amp drives wired headphones. |
| Display and controls | OLED I²C on PB6/PB7, active-low buttons on PC0/1/2/4/5 | Firmware handles debounce, tap and hold. Reset is separate. |
| Debug | J201 SWD, J203 UART, J202 BOOT0 | Which connector you're on decides whether pin 2 is power, data or boot select. |

![STM32 pin assignments from the Team 40 CubeMX project](figures/pinout.png)

**Figure 2.** STM32F401 pin config. For the routed nets and reference designators, open the KiCad project (six child sheets) in the archive. 

## 11/3 – Enclosure stack and PCB placement

Goal: fit the PCB, battery, display, controls and clip around the real board outline, and keep the battery away from solder joints.

- I used the 60 × 80 mm PCB as the datum.
- Supports sit at the four 3.2 mm holes: KiCad (103.5, 53.5), (156.5, 53.5), (103.5, 126.5), (156.5, 126.5).
- The board's underside is 13 mm above the outer rear face. That leaves a 36.5 × 64.5 × 7 mm cavity for the 35 × 62 × 5 mm battery.
- Case: 72 × 94 mm, 26 mm base, 2.4 mm lid, 1.6 mm bezel. Front height is 30 mm, not counting the clip.

![Enclosure CAD preview for original case](figures/prototype.png)

**Figure 3.** My original fit prototype. The lid comes off for access to the electronics; the screw-on clip holds the unit on a waistband.

![Dimensioned alignment drawing for PCB, ports and controls](figures/alignment.png)

**Figure 4.** My alignment drawing, taken from the PCB. I located all five button centers from the board, so there are fewer stacked-up dimensions between each plunger and its switch. Origin is the upper-left board corner.

Fit checks I planned: print a board gauge before the full case. Then seat the PCB on all four supports and check plug seating, card eject, OLED visibility and button return. The CAD uses a plain board slab, so it can't tell me the populated-board height or how long the clip lasts. 

## 11/10–11/11 – Port fit and compact revision

Goal: bring the walls closer to the ports so cables and the card reach their connectors without pushing the PCB sideways.

My base and lid slicer files are dated 11/10. Photos of the printed case (11/11 notes) showed openings that were too big and walls too far from the connector mouths. The board looked aligned at all four holes, with no screws installed yet.

Revision 04: I shrank the footprint to **66.4 × 85.8 mm** and kept the battery, PCB and plunger heights the same.

| Change | New geometry | Check I specified |
|---|---|---|
| USB-C | 10.2 × 4.3 mm opening, 15.5 × 8.4 mm recess, setback ~3.0 mm (was 8.0 mm) | Plug seats fully with a real cable. |
| microSD | 12.2 × 2.8 mm slot along the card path | Real card inserts and spring-ejects. |
| Headphones | 6.4 mm bore, 9 mm counterbore, setback 2.3 mm | Plug seats with no side load on the jack. |
| Slide switch | 5 × 2.6 mm slot, 9 × 5.6 mm finger recess | Both positions reachable. |
| Fasteners | 4× M3 × 20 through lid sleeves and PCB into base posts | Screws engage and the PCB stays flat. |

![Compact enclosure revision CAD](figures/compact.png)

**Figure 5.** Revision 04. My plan was to print an open-bottom port cage before a full reprint. The model passed the nominal clearance checks, but I have no record of a physical test of this revision. In December I went back to the original 72 × 94 mm case for the guided lid. [Rev 04 notes](evidence/compact-fit.md) · [CAD clearances](evidence/compact-clearances.json)

## 11/30 – Firmware baseline

Goal: figure out what we could test over UART and from a PC before full board integration.


- bring-up checks
- WAV player
- IMU FIFO parser
- cadence estimator
- WSOLA time-stretch
- battery monitor
- UI

The PC prepares the WAVs and INDEX.CSV. During playback the MCU:

- refills audio first
- polls the IMU every 20 ms
- updates cadence and battery every 250 ms
- redraws the display at 2 Hz

Cadence uses a 4 s autocorrelation window with a 0.7–5 Hz band-pass and peak interpolation.

Track and tempo: for track tempo *B* (BPM), target cadence *C* (SPM) and beat factor *m* (½, 1 or 2), the stretch ratio is **r = C/(mB)**. Example: 170 SPM on a 165 BPM track at one step per beat gives *r* ≈ 1.030. If *r* falls outside 0.90–1.10, the firmware switches tracks. WSOLA changes timing without changing pitch. In Target mode the track holds the chosen tempo, and a low-pass filter kicks in past a 3 SPM error, reaching full effect at 15 SPM.

Integration test plan:

- J203 UART at 115200 8N1: log cadence, ratio, track and underruns.
- Fixed-cadence sweep, then a 160→175 SPM step.
- Underrun count after 10 min of continuous playback on hardware.
- A 441 Hz bring-up tone for left, right and both channels is already in the code.


## 12/1 – Regulator bring-up and rail short

Goal: find out why the digital rail wouldn't regulate, then find the rail-to-ground short that showed up afterward. Our team handoff records each rework step, including readings that changed between tries.

```mermaid
flowchart TD
  P["Bench supply positive, 3.7 V / 100 mA limit"] --> B["TP302 battery input"]
  B --> S["SW301 to TP303 VSYS"]
  S --> U["U302 and L301"]
  U --> D["TP304 digital 3.3 V"]
  D --> F["FB301 to TP305 audio 3.3 V"]
  D --> M["U201 MCU"]
  M --> C["C212 core supply"]
  G["Bench supply negative"] --> H["J203 pin 3 / board ground"]
```

**Figure 6.** First-power setup, redrawn from the handoff. Meter ground was TP306. The battery and USB had not been connected yet.

| Step | What we measured | What we thought |
|---|---|---|
| 1. Unpowered | R307 ≈100 kΩ, R308 ≈85 kΩ, R303 ≈3.3 kΩ | Baseline to compare after each rework. R307 is 560 kΩ nominal. |
| 2. First power | TP303 3.7 V. TP304, TP305, C212 all 0 V. No current draw. | Input reached the regulator side of the switch. |
| 3. Feedback and inductor | FB pads open in diode mode, later 1.4 V. TP304 then 12 mV at 3 mA. Inductor corner-to-corner read megohms. | Suspected a bad U302 feedback joint. Pulled and resoldered L301. |
| 4. After rework | TP304 went to 3.7 V. R307 ≈0 Ω, FB diode 0.4 V. After refitting U302: 0 V, then 0.5 V at 5 mA. Later input short: 0.007 V at 0.099 A. | Each rework state gave a different fault. Input feeding straight through and the current-limited short were separate problems. |
| 5. Brief regulation | Rail hit 3.3 V with no recorded change. C212 read 0.07 V (expected ≈1.2 V). | Likely an intermittent regulator joint. A good 3.3 V rail alone didn't prove the MCU core was powered. |
| 6. Output short | Supply sat at 1.67 V / 0.099 A. TP304–TP306 ≈1 Ω unpowered. TP304 0.000 V powered. | Output rail heavily loaded. A probe touching TP303 may have bypassed SW301 during one check. |

Set point: the U302 divider puts 0.5 V on FB at **0.5(1 + 560 kΩ/100 kΩ) = 3.30 V** (nominal values). Parallel paths in the circuit explain why R307 reads low in-circuit.

Finding the short: power off, Keysight 34461A in 2-wire Ω on the fixed 100 Ω range, nulled with the probes shorted. Black lead on TP306, red lead on the 3.3 V side of each cap. Readings include copper and contact resistance.

| Cap | C402 IMU | C205 MCU | C204 MCU | C308 reg | C502 SD | C311 audio |
|---|---:|---:|---:|---:|---:|---:|
| Ω | 1.295 | 1.319 | 1.370 | 1.374 | 1.467 | 1.573 |

The spread was only 0.278 Ω. Modeling the copper put the MCU area, header supply pins and IMU area within noise of each other, so the lowest reading (C402) doesn't pin down the bad part. Next steps we wrote down:

- unplug the headers
- remeasure TP304–TP306
- inspect the power/ground pins around U201

The MCU stayed a suspect; we never confirmed a single failed part.

![Original photograph of Team 40 populated board](figures/board.jpg)

**Figure 7.** Close-up of the U201 MCU pins on our board (IMG_1138). The placement map and schematic identify parts better than this photo. 

## 12/2 – Header fix, resistance recheck and crystal order

Goal: see if the low-resistance short was still there, find a way to program the board, and log the crystal order.

- **Header fix:** I corrected the probe spot to **J203**, the 3-pin UART header (pin 1 TX, pin 2 RX, pin 3 GND). Earlier readings taken there aren't the OLED supply pair.
- **Recheck:** I measured **35 kΩ TP304→TP306** and **18 kΩ J701 pin 1→2**. Both are far above the old ~1 Ω reading. J701 pins 1–2 should be the same ground and 3.3 V nets as TP306/TP304. I didn't write down why the two readings differ; next time I'll log probe polarity, settling time and what's plugged in. These readings don't prove the rail regulates under load or that the core voltage is right.
- **Programming:** I looked into using the ST-LINK on a NUCLEO-F401RE to program our board.
- **Crystal:** the order form (dated 12/2) asks for two 8 MHz, 8 pF crystals. In the final presentation we reported falling back to the internal clock when the external crystal wouldn't start. I don't have confirmation that either replacement was installed or started. 

## 12/2–12/3 – Clip, guided buttons and wire access

Goal: make the buttons easier to print and nicer to press, keep the original base, and leave room to test the board inside the case.

My clip slicer project is dated 12/2. Several button slicer projects and two lid packages are dated 12/3.

First replacement button:

- Raised the height above the lid from 1.0 to 2.5 mm. The 3.0 mm switch-contact tip stays at the same height.
- Added a 45° ramp under the 7.2 mm flange so it prints cleanly.
- For the trial print: 5 mm brim, broad face down on the bed. Watch for poor adhesion and the old unsupported ledge.

Guided lid (fixes side wobble):

- 5.4 mm shaft in a 5.8 mm bore. I made a coupon with 5.6, 5.8 and 6.0 mm bores to test on our printer.
- The longer guide needed a lower, tapered flange.
- Two 4.2 mm wire holes on 5.08 mm centers, lined up with J201 pads 3 and 7, for external GND and 3.3 V.
- Keeps the original 4× M3 × 6 PCB screws and M2.5 × 8 lid screws. The compact revision's M3 × 20 screws don't fit this base.

Clearance: **5.8 − 5.4 = 0.4 mm** across the diameter (0.2 mm per side when centered), so the shaft slides. Separately, a **0.2 mm vertical gap** at rest lets the switch release. CAD checks covered all five plungers at rest and pressed. I didn't record which coupon won or measure release force. 

## 12/4 – Scope photos

Goal: save the original photos of the board, supply and waveforms.

IMG_1145 and IMG_1146 show the powered bench setup and a periodic scope trace; 1146 shows more of the board and wiring. The photos tie a trace to a bench session, but nothing records the probe net, attenuation, load and firmware mode together. I can't get headphone-jack amplitude or frequency response from them. I also asked for separate edits to images for the presentation that day. The figures below are smaller copies of the originals.

![Original oscilloscope and supply photo IMG_1145](figures/bench-1145.jpg)

**Figure 8.** Wide bench view (IMG_1145).

![Original photograph IMG_1146 showing PCB connection and oscilloscope](figures/bench-1146.jpg)

**Figure 9.** Second bench view (IMG_1146). To redo the audio check, I'd label the channel and probe point, note the 32 Ω load and test tone, and save the scope measurement with the capture.

## 12/6–12/7 – Motion replay, final verification and presentation

Goal: write down what the prototype actually showed, what we only verified in software, and which physical tests have no data.

- **IMUs:** all three powered up but gave no valid live readings.
- **Replay:** we recorded a run on a phone and replayed it from microSD through the cadence firmware. Every steady stage was within 1 SPM of its reference, and 97% of cadence readings were valid. This tests the estimator on real running motion but skips live SPI capture.
- **Power and clock:** the buck-boost inductor also failed. We ran the board off an external regulator, reflowed floating MCU pins, cleared solder bridges and used the internal clock when the crystal didn't start.
- **Missing record:** we didn't record which fix cleared the 12/1 short.

| Item | Pass criterion | What we had at presentation |
|---|---|---|
| Live IMU | All three axes, no bad transactions | Not met. Three devices tried. |
| Cadence | ±1 SPM, 140–190 SPM | Replay result above. Per-stage values and the raw recording weren't available to me. |
| Tempo and settling | ±1 BPM (or half/double), ≤10 s after a ≥15 SPM change | Software only. The slide claims ≤0.05 BPM error on a 4-ratio 120 BPM drum loop. My own rerun is in the 12/7 entry. |
| Library and switching | 0.90–1.10 stretch, switch tracks outside it | 18 full songs covering 75–215 SPM. Coverage alone doesn't prove gap-free playback. |
| Streaming | 0 dropouts in 10 min | Criterion and underrun counter exist. No timed hardware log. |
| Audio level | ≤150 mV RMS max volume into 32 Ω | We reported **60 mV RMS**. The slide doesn't record the instrument settings or both channels. |
| Offset and response | Idle DC within ±5 mV; ±1 dB vs 1 kHz over 20 Hz–20 kHz | Slide 16: **3.375 mV** offset. No frequency sweep found. |
| Regulation and cutoff | 3.135–3.465 V up to 300 mA; shutdown at 3.30 ±0.05 V | Original regulator didn't work; an external one supplied 3.3 V. No load sweep or cutoff measurement. |
| Runtime | ≥2 h standalone | Slide 15 credits the professor with verifying it. No duration trace, wiring notes or start/end readings. |
| Display and controls | Active-low buttons, target 140–190 SPM in steps of 1, volume 0–15, works on battery | Ranges and button logic are in the firmware. No button-by-button or battery-only log. |
| Enclosure and mass | Wearable, controls reachable | Slide 14: **72 × 94 × 30 mm**, **124 g**. The iPhone 17 comparison is 177 g (53 g heavier). No per-part masses or scale record. |

Audio budget: amp gain = **2.2 kΩ / 33 kΩ ≈ 0.0667**. With a 2.1 V RMS DAC, that predicts about **140 mV RMS**. We talked about swapping both 2.2 kΩ feedback resistors for 2.0 kΩ, which would give about 127 mV RMS, but I have no record that we did it. The 60 mV figure is measured; 140 and 127 mV are my predictions. Knowing the real input level and gain setup would explain the gap. 

My slides (14–20):

- 14: mechanical stack, plunger release, mass
- 15–16: system and subsystem verification
- 17: takeaways
- 18: regulator, IMU and MCU failures and workarounds
- 19–20: changes for next time and questions

What we'd change: test each subsystem on its own first, check footprints and orientation before assembly, use a stencil and flux, install heat-sensitive plastic parts last, and buy spares.

Demos I'd most want to redo:

- live 3-axis capture from the board IMU
- load sweep of the repaired regulator
- timed playback with the final battery and enclosure

## 12/7 – Reproducing the firmware tests on my laptop

Goal: see if I could reproduce the archived firmware's test results, and attach the console output. This is a new run I did while writing this notebook.



| Test | My result |
|---|---|
| Simulated running, 140–190 SPM | Worst error 0.74 SPM. Free gait 0.94 SPM. Walking (90–130 SPM) 0.66 SPM. |
| Cadence steps | 160→175: 4.25 s. 175→160: 4.00 s. 140→160: 4.50 s. 190→170: 4.25 s. |
| Simulated sensor and FIFO | 170 SPM through simulated SPI/FIFO. A 203 Hz sensor rate estimated as 203.04 Hz. |
| Playback step | Commanded 160→175 SPM; tempo within ±1 BPM after 2.0 s. Timed from the injected command, so it excludes real sensing delay. |
| Track sweep | 140–190 SPM: ratios 0.902–1.098, 3 automatic switches, 4 tracks. |
| Half-time | At 190 SPM it picked a 90 BPM track with ×2. Output 94.90 BPM = 189.80 steps/min at 2 steps per beat. |
| Target-mode feedback | Target 170 SPM: cutoff 1,449 Hz at +9 SPM, 350 Hz at +16 SPM. |

| WSOLA ratio | Target (from 120 BPM) | Measured | Error |
|---:|---:|---:|---:|
| 0.90 | 108.00 | 108.08 | 0.08 BPM |
| 1.00 | 120.00 | 120.00 | 0.00 BPM |
| 1.05 | 126.00 | 126.05 | 0.05 BPM |
| 1.10 | 132.00 | 132.05 | 0.05 BPM |

My max error was **0.08 BPM**; slide 10 says **0.05 BPM**. Both pass ±1 BPM. I don't know which build or method the slide used, so I'm noting the difference rather than picking one. A simulation can't answer the IMU, analog output or battery questions from 12/6–12/7.

## Sources


1. L. M. Anderson et al. "What is the Effect of Changing Running Step Rate on Injury, Performance and Biomechanics? A Systematic Review and Meta-analysis." *Sports Medicine – Open*, 2022. Background for the cadence goal. [Record](https://pubmed.ncbi.nlm.nih.gov/36057913/)
2. R. J. Bood, M. Nijssen, J. van der Kamp and M. Roerdink. "The Power of Auditory-Motor Synchronization in Sports: Enhancing Running Performance by Coupling Cadence with the Right Beats." *PLOS ONE* 8(8), e70758, 2013. [Paper](https://doi.org/10.1371/journal.pone.0070758)
3. Our design doc also cites EN 50332-1 (portable audio measurement), IEC 62133-2 (lithium cells), the USB Type-C spec, IPC-2221 (PCB design), IEEE Code of Ethics §7.8 and the UIUC ECE 445 battery safety guidance. [Design doc pp. 32–36](evidence/design-document.txt)
