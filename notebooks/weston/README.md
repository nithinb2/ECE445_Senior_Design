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


