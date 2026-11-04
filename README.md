# ECE445_Senior_Design

ECE 445 Team 40: a portable, waist-clipped music player that matches song tempo to the runner's cadence.

## Repository layout

| Path | Contents |
|---|---|
| `docs/Design_Document_40.pdf` | Team design document |
| `docs/course/` | ECE 445 PCB checklist and PCBway Gerber check guide (FA25) |
| `firmware/team40/team40.ioc` | STM32CubeMX project (pin assignments and peripheral config) |
| `tools/music_prep/` | PC script: converts songs to WAV, detects BPM, writes `INDEX.CSV` for the SD card; WSOLA prototype |
| `hardware/stm32f401rb_pinout.png` | MCU pinout from CubeMX |
| `hardware/team40/` | KiCad 9 project: schematic (`team40.kicad_sch` + 6 sheets) and PCB (`team40.kicad_pcb`) |
| `hardware/team40/lib/` | Project symbols (`team40.kicad_sym`) and footprints (`team40.pretty`) for the ICM-42688-P, TPS63020 and EXLA1V0402 inductor |
| `hardware/team40/gerbers/` | Gerber and drill files plotted from the PCB |
| `hardware/team40/team40_gerbers.zip` | Same files zipped for the PCB order |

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
