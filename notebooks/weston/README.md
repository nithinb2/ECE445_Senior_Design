# Weston Heard - ECE 445 Notebook (Team 40)

## 9/1

Thinking of doing a game or some type of music device. The game would be a small gameboy like thing, possibly even an emulator, for small on the go games. A small oled display, barely enough to run it, showcased how small I could get it. Or Could do some kind of FM synthesizer or a sample based synth. Would have to work with MIDI inputs to synthesize them. Some kind of Midi playing device for music, and modulate how fast it can play music? Figure out what might work first, hardest to implement, inputs, outputs, size, etc. There are already a lot of synths on the market. Would also be large, unsure how big we are able to make our PCB's

## 9/3

Did a long run and kept slowing down to change songs on my earbuds/phone, thinking of doing a running device that could change songs or adjust them based on how fast you are going? Would have to do either some kind of audio resampling or some kind of time stretching audio algorithm to change the speed, or could transition songs. The pro of transitioning songs would be that I wouldn't have to focus on adjusting or modifying the original songs, but if speed is changing a lot and drastically it may be hard to actually listen to a full song. Maybe adjust based on the speed a little bit, then if i sprint or start walking then change songs to something slower. Could analyze on the fly but might be easier if analyzed before. Figure out some type of controls that could work

## 9/8

ROUGH DRAFT OF PROJ PROPOSAL

**Project Description**

I like to run outside, and I always have a problem of finding good songs that match my running pace. While there are apps that you can use to find your average running pace and match that to the songs you are playing, what if there was a device so that it could play music based on how fast you are running? Having to stop to change songs and getting your stride messed up because the song is 2 bpm too high for your strides so it is slowly messing up your running efficiency can be a silent killer in running. I also hate taking my phone on runs, so this would fix multiple problems the myself, along with others, tend to share about running.

**Expectations**

Will need a motion sensor to store information about the running. An output source will be needed to be able to be able to play the music, most likely a 3.5mm aux jack. A storage device to store the songs, a microcontroller to be able to control which songs play based on the speed. Will need to find out how beat mapped songs are stored, possibly run a time stretching/resampling algorithm to each track if the speed of the user changes, add thresholds to the change in pace to play a faster song if the speed changes drastically enough (run into a sprint)

**Goals**

Device that, when turned on and used while running, can play songs with BPM's that match to your running speed, whether it be a slow jog or a run. Can slowly adjust over the past few paces as to not try to change song speed at every single pace, mostly to get a sample at the beginning then start playing music to try and keep you on pace. Once it is set, it checks to see if user is still moving or stopped, so it knows whether or not to try to continue beat matching (shouldn't when stopped, could make it so it pauses when you stop to try and get you motivated). Should be able to store songs on device, beat matching should be done reasonably fast (within a few seconds of changing speed).

Having trouble finding groupmates, a few have already found groups and one has just fully not responded. May need to scale back based on how many (if any) partners I have.

## 9/11

For the PCB routing, make sure to do the power routing first. Those tend to take up the largest trace widths so it makes sense to do those first, and keep a lot of space for the rest of the signal traces. It also may be easier to keep some of the subsystems near each other on the PCB. Also dont be afraid to route through the bottom of the board, helps magnitudes when doing a trace all the way across the board. Had to redo my PCB many times due to problems with the trace, and I am not even sure if i was able to get it with full trace widths in the end. Design the PCB with forward thinking, don't just make sure everything fits. Also, figure out how we will mount our PCB to the device

## 9/15

![device sketch](2026-09-15_device_sketch.png)

Clamp on for not moving around and want it to feel less annoying than a phone in the pocket. Should have a standalone battery. Only need a crappy DAC since should only be powering some crappy earbuds, no fancy high impedance headphones.

First meeting with TA, availible same time every wednesday. Start coming in early to plan and have help verify parts before sourcing.

## 9/17

Figure out soldering sooner than later. Absolutely no directions for the soldering assignment. Spend multiple hours individually welding until one of the students was wondering why i didnt do the stamp of the soldering paste. Was manually welding the entire time. Before we do our PCB, make sure to figure out which ones should be done first, as for example the pins we had on the side of the PCB ended up melting because we had to re-solder our USB-C and other stuff multiple times, and ended up melting the plastic enclosures. Also should maybe verify each part before we put it on to make sure that we don't solder on a bad part.

## 9/18

Double check every part number. We were given a ferrite bead instead of a capacitor and spent hours trying to figure out what our problem was. TRUST NO ONE!!!!! But seriously verify everything.

![soldering assignment board front](2026-09-18_soldering_board_front.jpg)
![soldering assignment board back](2026-09-18_soldering_board_back.jpg)

Was super annoying to solder. This one barely had traces under, maybe we route more under to make it easier. Funnily enough you can see the capacitor where the ferrite bead should be on the board.

Also the STM32 chip didn't work? IDK if its defective but a lot of people had same problem, could be problem with the software we are using

## 9/21

Did a meeting with groupmates to see if we need to go to the machine shop. We all agreed to the fact that first of all, we don't need something made of metal for this enclosure, as plastic will keep the device as light as possible. Also, we decided that doing a 3d printed enclosure would help with rapid prototyping of our device. So we didn't end up doing a machine shop meetup.

## 9/25

I ended up doing the most soldering out of our group, so I think I will take care of the hardware side of things, while Alan and Nithin focus on the software stuff and some of the PCB high level design stuff.

## 9/28

Went through the parts list from our proposal to see if we could actually build the thing from it. The E-Shop form has an STM32F401RBT6 for free so going with that instead of buying another chip, and we can get 3 of em in case we mess one up.

The lab drawers have most of the resistors, caps, buttons and headers, but none of the main chips. So the DAC (PCM5102A), headphone amp, charger (MCP73831), SD socket and headphone jack come from DigiKey. All in stock today. 

Trying to get as many parts free as possible, not sure if we get points for having ours cheaper 

## 9/29

Went to the PCB review session, got some good tips especially on batteries. Originally was thinking of using some off the counter batteries to maybe get some "hot-swappable" points but it may be easier to do some cylinder batteries. Could do a battery with the power protection and everything else built in, but I would like to have a  working battery percentage meter, so while it may be harder to implement, I do think for us it will be worth it in the long run, as it will give us some complexity.

Also went back and forth on how to turn it on and off, since I don't want it shutting off mid run:
- slide switch: 1 part, no code, only moves if something pushes it sideways
- hold a button, might needs 2 diodes, a pin holding the power on, and firmware, and a waistband could still squeeze it
- push on/push off button from the lab drawers: free but it sticks out, easy to push while running

Going with the slide switch.

The OLED hooks straight to the microcontroller with 4 wires and the pullups are already on the module so no extra parts.

## 10/2

Design doc due tonight. Went through 11 versions of it today. Also made the device mockup for it.

![device mockup](2026-10-02_device_mockup.png)

Mockup for the design doc. Songs get analyzed on the laptop, go onto the SD card, and the device clips on.

## 10/6

Started the schematic in KiCad. Doing it like the CAD assignment, one box per subsystem with global labels between them instead of wires running everywhere. Most of the footprints we need are already in KiCad, but making sure the footprints line up with whats online.

## 10/7

Design review. TA gave us idea protected LiPo with a buck boost converter. Makes sense since the LiPo goes from 4.2V down to 3.0V, so it's above 3.3V when full and below it when low, and a buck boost holds 3.3V the whole way. The protection being built into the cell also means less for us to get wrong.

Screwing pcb thru the enclosure may work well, only 4 screws to hold whole thing together, but not sure for enclosure whether or not to do a printed clip or just screw it on. 

## 10/13

Sorted the parts into what I can grab from self service, what goes on the E-Shop form, and what has to be a DigiKey order.


using an Arduino Nano Every for now, cheapest options and couldnt find any stm dev boards in time

doing the controls and the battery monitor, with the serial monitor as the "screen".

Buttons when off read high and pressed read low

rails had no power at first. The gold pads on the Nano  live but the breadboard holes weren't, because the header pins weren't soldered. Soldered them. Wish they put that on the instructions
presses only registered half the time and holds lasted way too long. I had the buttons wired wrong. Rewired, now all 5 work.
just added hold to repeat for the target cadence: +1 on the press, then after 0.5s it goes 12 per second until I let go. Range is 140 to 190 like specs say. Volume is 0 to 15.

for battery monitor: bench supply acting as the battery, two 100k resistors and a cap, middle point into A0. Should read half, so 4.2V in = 2.1V at A0.

got about 1.2V at first. forgot Nano was unplugged, the A0 pin drags the divider down when the chip has no power.
with the Nano powered it reads  1.95V. close enough, the rest is a calibration number in the code (1.054, set by matching the serial monitor to the DMM at 3.70V)

percent rn is a straight line from 3.30V to 4.20V. At 3.7V it says 44%, which looked wrong but that's what the line gives: (3.7 - 3.3) / (4.2 - 3.3) = 44%. A LiPo doesn't drain in a straight line so this should be a curve later. Leaving it for now.

shuts down at 3.30V like the design doc says (yay!)


## 10/14

cleaned up the demo sketch for readability. used claude code to help jelp write some of the breadboard demo code because lord knows im learning arduino just for this. All is to spec, will  rewrite anyway for when we swap to the STM

```cpp
// Team 40 breadboard demo, Nano Every instead of STM32
// covers the controls, the battery monitor, and a stand-in for the DAC + filter
// no screen yet, so the Serial Monitor (115200) is the display


// pins
// buttons short their pin to GND when pressed, 12k pull-ups to 5V hold them high otherwise
const uint8_t buttonPins[5] = {2, 3, 4, 5, 6};
enum { playButton, upButton, downButton, leftButton, rightButton };
const char* const buttonNames[5] = {"Play", "Up", "Down", "Left", "Right"};

const uint8_t ledPin = 9; // 330 ohm, ~8 mA
const uint8_t batteryPin = A0; // middle of the divider
// audio comes out the A4 header pin, through the RC filter, then to the earbuds


// battery
const float dividerRatio = 2.0; // 100k/100k halves it, so 4.2 V full is 2.1 V at the pin
const float adcRefVoltage = 2.5; // chip's internal ref, USB 5V sags and drifts

// board read 3.51 V when the DMM read 3.70 V
// scale by the difference so it matches the meter
const float voltageDividerVal = 1.05413105; // 3.70 / 3.51

const float shutdownVoltage = 3.30; // design doc cutoff, protects the LiPo
const float restoreVoltage = 3.50; // gap so noise at 3.30 doesn't flicker it on/off
const float fullVoltage = 4.20; // full LiPo


// limits
// ranges from the design doc
const int minStepsPerMinute = 140;
const int maxStepsPerMinute = 190;
const int maxVolume = 15; // 16 levels, 0-15

const unsigned long modeHoldMs = 2000; // hold Play 2 s to switch mode

// tapping 140 -> 190 is 50 taps, so holding speeds it up
const unsigned long fastStepDelayMs = 500; // hold Left/Right this long...
const int fastStepsPerSecond = 12; // ...then step this fast

// buttons bounce for a few ms, only trust 4 matching reads in a row
const unsigned long buttonSampleMs = 5;
const uint8_t debounceSamples = 4; // 4 x 5 ms = 20 ms

const unsigned long ledFlashUs = 60000; // 60 ms flash per beat, easy to see


// audio
// no DAC chip on this board, so PWM + an RC filter stands in for the PCM5102A + its output filter
// PWM runs at 62.5 kHz (way above hearing), the filter smooths it into the actual sound
const unsigned long sampleRate = 16000; // samples per second, plenty for a beep
const unsigned int beepHz = 880; // metronome tick pitch
const unsigned int testToneHz = 1000; // design doc's 1 kHz test tone for the 150 mV check
const uint16_t beepSamples = 1024; // 64 ms per tick at 16 kHz, power of 2 keeps the fade math cheap

int8_t sineTable[256]; // one cycle of a sine, filled in setup
volatile uint16_t phase = 0; // where we are in the sine
volatile uint16_t phaseStep = 0; // how far to move each sample, sets the pitch
volatile uint8_t audioLevel = 0; // 0-127, from the volume setting
volatile uint16_t beepSamplesLeft = 0;
volatile bool isTestToneOn = false;


// placeholder songs, the real ones come from the BPM csv on the SD card
struct Song {
  const char* name;
  int bpm;
};

const Song songList[] = {
  {"Track 1", 150},
  {"Track 2", 160},
  {"Track 3", 170},
  {"Track 4", 175},
  {"Track 5", 185},
};
const int songCount = sizeof(songList) / sizeof(songList[0]);


// state
bool isTargetMode = true; // false = Follow
bool isPlaying = false;
bool isShutDown = false;

int targetStepsPerMinute = 170;
int volume = 8;
int currentSong = 0;
float batteryVoltage = 0;

// per-button tracking for debounce and holds
bool buttonIsDown[5];
bool lastReading[5];
uint8_t sameReadingCount[5];
unsigned long pressedAt[5];
long fastStepsDone[5];
bool modeSwitched = false; // so letting go of Play after a mode switch doesn't also pause

unsigned long lastButtonCheck = 0;
unsigned long lastBatteryCheck = 0;
unsigned long lastBeatTime = 0;


// runs 16000 times a second, makes the next audio sample
ISR(TCB2_INT_vect) {
  TCB2.INTFLAGS = TCB_CAPT_bm; // clear it or it fires again right away

  phase += phaseStep;
  int8_t wave = sineTable[phase >> 8];

  uint8_t level = 0;
  if (isTestToneOn) {
    level = audioLevel; // steady tone
  } else if (beepSamplesLeft > 0) {
    // fade out over the tick so it doesn't click
    level = ((uint16_t)audioLevel * (beepSamplesLeft >> 2)) >> 8;
    beepSamplesLeft--;
  }

  // centered at 128 (half duty), the sine swings it up and down
  uint8_t duty = 128 + ((wave * level) >> 7);
  TCB0.CCMP = ((uint16_t)duty << 8) | 0xFF; // high byte = duty, low byte = period (255)
}


void setupAudio() {
  for (int i = 0; i < 256; i++) {
    sineTable[i] = (int8_t)(127 * sin(2 * PI * i / 256.0));
  }

  // TCB0 makes the PWM, moved off D6 (Right button) onto PA2, which is the A4 header pin
  PORTMUX.TCBROUTEA &= ~PORTMUX_TCB0_bm;
  PORTA.DIRSET = PIN2_bm;
  TCB0.CCMP = 0x80FF; // start at 50%, silent
  TCB0.CTRLB = TCB_CNTMODE_PWM8_gc | TCB_CCMPEN_bm;
  TCB0.CTRLA = TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm; // 16 MHz / 256 = 62.5 kHz

  // TCB2 is the sample clock (tone() uses TCB1 and millis uses TCB3, so this one's free)
  TCB2.CCMP = F_CPU / sampleRate - 1;
  TCB2.CTRLB = TCB_CNTMODE_INT_gc;
  TCB2.INTCTRL = TCB_CAPT_bm;
  TCB2.CTRLA = TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm;
}


void setPitch(unsigned int hz) {
  uint16_t step = (uint32_t)hz * 65536UL / sampleRate;
  noInterrupts(); // 16-bit value the ISR reads, don't let it see half an update
  phaseStep = step;
  interrupts();
}


void startBeep() {
  if (isTestToneOn) {
    return; // test tone owns the speaker
  }
  setPitch(beepHz);
  noInterrupts();
  beepSamplesLeft = beepSamples;
  interrupts();
}


// volume 0-15 -> 0-127 for the sample math
void updateAudioLevel() {
  audioLevel = (uint8_t)(volume * 127 / maxVolume);
}


// Target mode: LED shows the pace you set
// Follow mode: no IMU yet, so it shows the song's BPM
int currentLedBpm() {
  if (isTargetMode) {
    return targetStepsPerMinute;
  }
  return songList[currentSong].bpm;
}


// straight line, 3.30 V = 0% to 4.20 V = 100%
// real LiPo curve isn't linear, fine for the demo
int batteryPercent() {
  float fraction = (batteryVoltage - shutdownVoltage) / (fullVoltage - shutdownVoltage);
  return constrain((int)(fraction * 100), 0, 100);
}


// one line with everything on it, stands in for the OLED
void printStatus(const char* reason) {
  Serial.print(F("["));
  Serial.print(reason);
  Serial.print(F("] "));

  Serial.print(isTargetMode ? F("TARGET") : F("FOLLOW"));
  Serial.print(isPlaying ? F(" | playing") : F(" | paused "));

  Serial.print(F(" | target "));
  Serial.print(targetStepsPerMinute);
  Serial.print(F(" steps/min"));

  Serial.print(F(" | vol "));
  Serial.print(volume);
  Serial.print(F("/15"));

  Serial.print(F(" | "));
  Serial.print(songList[currentSong].name);
  Serial.print(F(" ("));
  Serial.print(songList[currentSong].bpm);
  Serial.print(F(" BPM)"));

  Serial.print(F(" | LED "));
  Serial.print(currentLedBpm());
  Serial.print(F(" BPM"));

  if (isTestToneOn) {
    Serial.print(F(" | TEST TONE"));
  }
  Serial.println();
}


// button layout from design doc section 1.2
void buttonPressed(int button) {
  pressedAt[button] = millis();
  fastStepsDone[button] = 0;

  // Play waits, tap vs hold isn't known until release or 2 s
  if (button == playButton) {
    modeSwitched = false;
    return;
  }

  // battery's dead, ignore everything
  if (isShutDown) {
    return;
  }

  switch (button) {
    case upButton:
      volume = constrain(volume + 1, 0, maxVolume);
      updateAudioLevel();
      break;

    case downButton:
      volume = constrain(volume - 1, 0, maxVolume);
      updateAudioLevel();
      break;

    case rightButton:
      if (isTargetMode) {
        targetStepsPerMinute = constrain(targetStepsPerMinute + 1, minStepsPerMinute, maxStepsPerMinute);
      } else {
        currentSong = (currentSong + 1) % songCount; // next song, wraps
      }
      break;

    case leftButton:
      if (isTargetMode) {
        targetStepsPerMinute = constrain(targetStepsPerMinute - 1, minStepsPerMinute, maxStepsPerMinute);
      } else {
        currentSong = (currentSong + songCount - 1) % songCount; // previous song, wraps
      }
      break;
  }

  printStatus(buttonNames[button]);
}


void buttonReleased(int button) {
  // full line once after a fast hold, it only printed short ones while stepping
  if (fastStepsDone[button] > 0) {
    printStatus("Hold done");
    return;
  }

  // only a short tap on Play does anything on release
  if (button != playButton || modeSwitched || isShutDown) {
    return;
  }

  isPlaying = !isPlaying;
  lastBeatTime = micros(); // restart the beat so the first flash isn't random
  if (isPlaying) {
    startBeep(); // first tick right away
  }
  printStatus(isPlaying ? "Play" : "Pause");
}


// holding Left/Right in Target mode, 12 steps a second after 0.5 s
// counts how many steps are owed since the hold started instead of timing each one,
// so it stays 12/s even if printing slows the loop down
void fastStepWhileHeld(int button, unsigned long now) {
  if (!buttonIsDown[button] || !isTargetMode || isShutDown) {
    return;
  }

  unsigned long heldFor = now - pressedAt[button];
  if (heldFor < fastStepDelayMs) {
    return;
  }

  long stepsDue = 1 + (long)(heldFor - fastStepDelayMs) * fastStepsPerSecond / 1000;

  while (fastStepsDone[button] < stepsDue) {
    fastStepsDone[button]++;

    int before = targetStepsPerMinute;
    int direction = (button == rightButton) ? 1 : -1;
    targetStepsPerMinute = constrain(targetStepsPerMinute + direction, minStepsPerMinute, maxStepsPerMinute);

    // short line here, the full one was too long and lagged the monitor
    if (targetStepsPerMinute != before) {
      Serial.print(F("target "));
      Serial.print(targetStepsPerMinute);
      Serial.println(F(" steps/min"));
    }
  }
}


// reads the pin register directly
// digitalRead() also switches off any PWM on that pin's timer, and D6 shares TCB0 with the audio
bool pinIsLow(uint8_t pin) {
  return !(digitalPinToPortStruct(pin)->IN & digitalPinToBitMask(pin));
}


// runs every 5 ms
void checkButtons() {
  unsigned long now = millis();

  for (int button = 0; button < 5; button++) {
    bool reading = pinIsLow(buttonPins[button]); // LOW = pressed

    // reading changed, start counting over
    if (reading != lastReading[button]) {
      lastReading[button] = reading;
      sameReadingCount[button] = 1;
    } else if (sameReadingCount[button] < debounceSamples) {
      sameReadingCount[button]++;
    }

    // 4 matching reads = real press/release, not bounce
    if (sameReadingCount[button] >= debounceSamples && reading != buttonIsDown[button]) {
      buttonIsDown[button] = reading;

      if (reading) {
        buttonPressed(button);
      } else {
        buttonReleased(button);
      }
    }
  }

  fastStepWhileHeld(leftButton, now);
  fastStepWhileHeld(rightButton, now);

  // switch the moment Play hits 2 s, don't make them let go first
  bool playHeldLongEnough = buttonIsDown[playButton] && now - pressedAt[playButton] >= modeHoldMs;
  if (playHeldLongEnough && !modeSwitched && !isShutDown) {
    modeSwitched = true;
    isTargetMode = !isTargetMode;
    printStatus("Play held 2 s -> mode");
  }
}


// type t in the Serial Monitor to toggle a steady 1 kHz tone (for the scope / 150 mV check)
void checkSerialCommands() {
  if (!Serial.available()) {
    return;
  }

  char command = Serial.read();
  if (command != 't' || isShutDown) {
    return;
  }

  isTestToneOn = !isTestToneOn;
  if (isTestToneOn) {
    setPitch(testToneHz);
  }
  printStatus(isTestToneOn ? "Test tone on" : "Test tone off");
}


float readBatteryVoltage() {
  // average 16 reads to smooth out ADC noise
  long total = 0;
  for (int i = 0; i < 16; i++) {
    total += analogRead(batteryPin);
  }

  float pinVoltage = total / 16.0 / 1024.0 * adcRefVoltage; // 10-bit ADC -> volts at the pin
  return pinVoltage * dividerRatio * voltageDividerVal; // undo the divider, then calibrate
}


// once a second, print the battery and shut down / come back if needed
void checkBattery() {
  batteryVoltage = readBatteryVoltage();

  Serial.print(F("Battery: "));
  Serial.print(batteryVoltage, 2);
  Serial.print(F(" V  "));
  Serial.print(batteryPercent());
  Serial.println(F("%"));

  if (!isShutDown && batteryVoltage <= shutdownVoltage) {
    isShutDown = true;
    isPlaying = false;
    isTestToneOn = false; // no sound when it's "off"

    Serial.print(F("*** LOW BATTERY at "));
    Serial.print(batteryVoltage, 2);
    Serial.println(F(" V -> SHUTDOWN, buttons disabled ***"));
  } else if (isShutDown && batteryVoltage >= restoreVoltage) {
    isShutDown = false;

    Serial.println(F("*** Battery recovered -> back ON ***"));
    printStatus("Power on");
  }
}


// flash the LED and tick the speaker once per beat while playing
void updateMetronome() {
  if (!isPlaying || isShutDown) {
    digitalWrite(ledPin, LOW);
    return;
  }

  // micros, whole ms would round the tempo (170 BPM would really be 170.5)
  unsigned long beatLength = 60000000UL / currentLedBpm();
  unsigned long now = micros();

  // add one beat instead of setting it to now, otherwise small delays pile up and it drifts
  if (now - lastBeatTime >= beatLength) {
    lastBeatTime += beatLength;
    startBeep();
  }

  bool ledOn = now - lastBeatTime < ledFlashUs;
  digitalWrite(ledPin, ledOn ? HIGH : LOW);
}


void setup() {
  Serial.begin(115200);

  // external pull-ups do the work, so plain INPUT
  for (int button = 0; button < 5; button++) {
    pinMode(buttonPins[button], INPUT);
  }
  pinMode(ledPin, OUTPUT);

  analogReference(INTERNAL2V5);
  analogRead(batteryPin); // first read after switching the ref is junk, toss it

  setupAudio();
  updateAudioLevel();

  Serial.println(F("Team 40 demo. Play: tap = play/pause, hold 2 s = mode. Up/Down = volume 0-15."));
  Serial.println(F("Left/Right = target steps/min in Target mode (hold to go fast), song in Follow mode."));
  Serial.println(F("Type t + Enter for a steady 1 kHz test tone."));

  checkBattery();
  printStatus("Start");
}


void loop() {
  unsigned long now = millis();

  // buttons every 5 ms
  if (now - lastButtonCheck >= buttonSampleMs) {
    lastButtonCheck = now;
    checkButtons();
  }

  // battery once a second
  if (now - lastBatteryCheck >= 1000) {
    lastBatteryCheck = now;
    checkBattery();
  }

  checkSerialCommands();
  updateMetronome();
}
```




for later, we need the divider instead of the battery straight into the pin: the ADC can only read up to its reference (2.5V internal on the Nano), and the battery is 3.0 to 4.2V. reading it at half and doubling is the only way i can think to fix it, unless some maniac wants to wants to divide by a fraction (we use whole numbers in this family)


## 10/15

Alan routed the PCB, just took a look to make sure everything holds up, and theoretically works (i swear in ECE everything works in theory but never in practice, so please work)

Alan hit buzzer beater PCB submission. Was gonna do a later round but TA's at breadboard demo said if we dont order before the fourth one we are essentially fucked, ill take their word for it.

## 10/27

Got notification for spotify running mode lol, even two different modes: One that tracks speed and adjusts, and one that wants you to maintain a tempo. Guess it supports the fact that we have an idea that a company like spotify would want to implement. Now it just means our main selling point is an alternative to it where you can not only use the mode without a device, but actually be able to own the songs that you load onto there.

![spotify running mode](2026-10-27_spotify_running_mode.jpg)

## 11/3

Trying to get audio going for the progress demo since the PCBs aren't here yet. Found some stm dev boards all 5 of the stm32 are partially or fully broken. 

The 5V on most of them are fine (except 1 or 2) but the 3.3V, which is the main reason id swap all of my stuff this week, to get the audio working just isnt working so theres no reason to swap for now, just wait for our PCB to get in.

Readings i got while debugging

| what | reading |
|---|---|
| ST-Link target voltage | 0.00V, then 0.11V after jumpering PWR to U5V |
| 5V pin | 4.924V |
| 3V3 pin | 21.4mV |
| 3V3 to GND, unpowered | about 8 ohms |
| IDD jumper off, right pin to GND | 44 ohms |
| IDD jumper off, left pin to GND | 10 ohms |
| 3V3 pin powered, IDD jumper off | 0.12V |

IDK why there even in the supply closet if theyre broken, maybe its because they know I love debugging and wasting time!



Gave up on it and did audio on the Arduino breadboard instead. The Nano has no DAC so a fast PWM pin stands in for it, with an RC filter after



Cutoff is 1 / (2 pi x 1k x 0.1uF) which is abt 1.59kHz. Ran scope on on pre&post filter The sine on ch2 looks jagged, that's the PWM getting through since it's only one RC stage. Didn't try a real audio file, because the nano every sucks and its not worth for now. Audio probably low quality because of how low res the output is anyway


## 11/4

Boards arrived today. 
Individual progress report also due tonight, writing that it and abt to turn it in.

Changed some stuff since the design review that went in the report: E-Shop didn't have the 560k and 3.3k resistors so those are now 464k/82k and 3.16k.

Planning some board  bard tests for next week, not tring to hit a buzzer beater for this project

Got our progress demo done too, they are very worried we dont have PCB stuff yet but ours literally arrived this morning lmao. Gonna have to lock in

## 11/11

Started the mock presentation slides (since having 3 people solder is like having 2 backseat drivers). And plus getting ahead stuff always helps. 


## 11/17

Finished soldering the board, all parts are on.

Swapped 2.2k resistors for 2k resistors, doesnt matter as if you use same for left and right the audio stays balanced. Although we do lose some volume, but hey our project never said it had to be a certain amount of loud, if anything it said it couldnt be too loud bc of the safety guidelines.
Comparison 2.2k: 0.067 gain, 140mV RMS max & 2k: 0.061 gain, 127mV RMS max

Both are under the 150mV limit. 

STM32 has two dots on it. Pin 1 is the one at the lower left when the text reads right side up. On the board that corner points toward J701 and J201.

look for bridges under the microscope, then continuity with no power, then a current limited bench supply and NOT the battery. Do not want to fry this chip. No two stm2 pins next to each other are supposed to be connected (except for like 64 and 1), so any beep between neighbors is a bridge, and try to fix it. Other group said flux pens might be useful for it.



## 11/30

Alan stayed over break, worked on project a little. (DAWG)

Mock demo and mock presentation today. Better than expected, was worried about time but filled up more than enough

Checks before turning it on: r307 about 100k, r308 about 85k, r303 about 3.3k. No beeps between stm32 pins.

First power up, 3.7V at 100mA limit into TP302 with ground on TP306, switch on. Supply shows no current. TP303 has 3.7V but TP304 (the 3.3V rail) is basically zero, same with TP305 and C212. So the battery voltage gets to the buck boost and nothing comes out. Can't reach the L301 pads, they're under the part.

![power schematic](schematic_power.png)

Power page of the schematic so i can see what i'm probing.

## 12/1

Whole afternoon on the regulator (U302) w/ the keysight DMM. Still nothing out of it
- diode test on TP303 reads 0.775V so the input side is fine
- feedback pads read open both ways, pin 3 of U302 wasnt even soldered. fixed, reads 1.4V now
- powered it: 12mV on TP304 at 3mA. so its switching but nothing actually comes out
- corner to corner on U302 (thru the inductor) reads megaohms when it should be under 1 ohm. each corner is 0.45V to ground on diode mode so the chip pins are at least touching
- took L301 off, bare pads are abt 500 ohms to ground and open to each other so the pads are fine. put it back
- resoldered U302 and now TP304 reads 3.7V, input is going straight thru. bridges under the chip (TP303 to TP304 600 ohms, R307 abt 0, R308 abt 500)
- pulled U302 and put it back: 0V, then 0.5V at 5mA, then a dead short on the input (0.007V at 0.099A). cleared it
- then the rail just came up to 3.3V with nothing changed?? so theres a joint on U302 that comes and goes
- next power up the supply sat at 1.67V and 0.099A. TP304 to TP306 reads 1 ohm with power off, so now the 3.3V rail itself is shorted somewhere. great!

To find it w the power off: nulled the meter, black on TP306, red on the 3.3V side of each cap. lowest number is closest to the short

C402 (motion sensor) 1.295, C205 1.319, C204 1.370, C308 (regulator) 1.374, C502 (SD) 1.467, C311 (audio) 1.573 ohms

So its by the motion sensor or the stm32, not the regulator. 1.3 ohms feels more like a dead part than a solder bridge

also made a tool with claude that lets me search a part number and it shows on my actual picture of our circuit board, pretty cool for debugging, lets me keep notes on specific parts and what they should be reading. 

## 12/2

Round 2 of the same test: C401 (motion sensor) 0.140, C206 0.156, C208 0.157, C207 0.162, C203 0.170, C202 0.193, C201 0.220 ohms

Lowest at the motion sensor so pulled U401. the hard short went away but theres still abt 1.4 ohms. took C402 and C403 off too, both test fine on their own so its not them

Round 3 w those off: C207 1.384, C203 1.387, C402 pad 1.396, C401 1.401, C205 1.406, C206 1.407, C202 1.414, C201 1.417, C204 1.468, C308 1.480 ohms

Now lowest at the lower left of the stm32 (pins 12, 13, 18, 19). photos of the pins dont show a bridge. took the whole stm32 off and TP304 to TP306 reads over 20k. short is gone!! so there were two, one at the motion sensor and one at or under the stm32

Regulator still doesnt work even w the chips off tho. TP304 near 0V, input 3.7V at 0.004A. resoldered L301 like 5 times and corner to corner on U302 still reads megaohms. the L301 pads are completely under the part so cant get the iron on them or even see the joint. idk if its not soldered, a dead inductor, or a pad i lifted. problem for another day

for now gonna feed 3.3V from outside so we can at least test everything else before the demo

## 12/3

L301 off, bench supply at 3.3V into J201, new stm32 on. 

SCREEN WORKS LFG. Alan's test firmware says "BRING-UP 6 FAIL": oled ok, then clock, vbat, PLAY, imu, sddet, mount all fail

- PLAY: reads low while the other 4 buttons read high. switch itself tested fine, stm32 pin 8 just wasnt soldered. reflowed pins 5 to 8 and all five read right now

- SD: card is fine (32GB FAT32, 6 tracks), some of the card lines werent reaching the stm32. more soldering on the top edge pins and it mounts

- clock: crystal doesnt start. firmware falls back to the internal one so leaving it

- vbat: no battery hooked up so thats expected


By tonight only vbat and imu fail. buttons, SD and the audio tones all pass

The motion sensor (U401) is the problem child. should answer 0x47 and gives 0x00. tested by clocking the SPI lines by hand thru the programmer:

first every register reads 0x00. then after soldering: nothing at all, data line just floats. then after reflow: back to all 0x00. then after another resolder: nothing again. See a pattern? 

No bridges between the 4 lines and none stuck. each line only goes from one stm32 pin (20 to 23) to one sensor pad, and the vias are covered so theres nowhere to probe. checked our wiring against the datasheet pin table and its allowed. flips every time i rework it, so either a bad joint under the chip or the chip is just dead. third IMU BTW

going to use phone timed run instead, so we can verify the rest of everything works, same sampling rate and format as the on board imu would give, so essentially a substitute

![phone run steps per minute](2026-12-03_phone_run_spm.png)

steps per minute in the phone recording vs what the metronome was set to. Alan is putting this on the SD card so the board runs its real cadence code on it

## 12/4

Final demo day

Running off the battery now: LiPo (abt 3.9V) into an LM3940 3.3V regulator on a breadboard, then into the board's 3.3V pin. has to be like this since the buck boost is still dead. downside is a linear regulator needs more than 3.3V going in so we cant use the bottom of the battery. still lasts at least 2 hours and 40 minutes so its not like it matters lol

![meter](2026-12-04_meter_3v3.jpg)

3.246V on the meter with the bench supply off and the device running. 

![device on battery](2026-12-04_device_on_battery.jpg)

running off the LiPo. battery shows --% bc the battery sense isnt wired up

Audio on the scope at the headphone jack:

![scope rms](2026-12-04_scope_rms_music.jpg)

60.44mV RMS with music playing. less than our max volume

![scope readout](2026-12-04_scope_ch3_readout.jpg)

3.375mV on ch3 at 10mV/div, for the DC offset

![fft](2026-12-04_scope_fft_tone_comb.jpg)

FFT w/ tones from 1k to 20k all playing at once


Demo went fine i guess? didnt really get a lot of feedback so assuming all went fine

## 12/6

Working on final presentation. Nun much


## 12/7

Final presentation went good i thinK? almost went over on time, TA told prof to hurry up other presentations and idk if that was directed at us

## 12/9

Worked on final report, was fun!

## 12/10

gonna turn in this notebook lol. realized i didnt have a lot of stuff about our TA but its bc we only like 3 meetings outside of the mandated demos and stuff