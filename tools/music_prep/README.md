# music_prep

PC-side music preparation for the Team 40 player. Converts songs to the WAV format the firmware plays, detects each song's tempo, and writes the `INDEX.CSV` the firmware looks tracks up in.

## Setup

Needs Python 3.10+ and [ffmpeg](https://ffmpeg.org/download.html) on your PATH.

```
cd tools/music_prep
pip install -r requirements.txt
```

## Usage

```
python -m music_prep prep <songs folder> <SD card or output folder>
python -m music_prep analyze song.wav
python -m music_prep stretch in.wav out.wav 1.05
python -m pytest
```

`prep` converts every song to 16-bit, 44.1 kHz stereo WAV named `TRK001.WAV`, `TRK002.WAV`, … and writes `INDEX.CSV`:

| Column | Meaning |
|---|---|
| `file` | WAV name on the card (8.3 so FatFs doesn't need long-name support) |
| `bpm` | Detected tempo. Can be off by an octave, so the firmware compares against cadence, half and double |
| `confidence` | How clearly the tempo stands out. Low values are worth checking by ear |
| `first_beat_s` | Time of the first beat, for beat-aligned track switches |
| `duration_s` | Track length |
| `title` | Original file name |

Rows are sorted by BPM.

## Layout

| File | Job |
|---|---|
| `music_prep/audio.py` | ffmpeg conversion, WAV read/write |
| `music_prep/bpm.py` | Onset envelope, autocorrelation tempo estimate, beat phase |
| `music_prep/index.py` | `INDEX.CSV` format |
| `music_prep/match.py` | Track choice and stretch ratio for a cadence (same rules the firmware will use) |
| `music_prep/wsola.py` | WSOLA time stretch prototype, to port to the MCU |
| `tests/` | Synthetic drum loops checking tempo within ±1 BPM, beat phase, WSOLA and matching |

## Next steps

- Test `bpm.py` on real songs and tune the octave choice (`PRIOR_CENTER`) for running music.
- Add a fixed-point WSOLA version that matches what will run on the STM32.
- Add the target-mode low-pass filter prototype.
