import argparse
import sys
from pathlib import Path

from scipy.io import wavfile

from .audio import AUDIO_EXTS, convert_to_device_wav, load_mono, save_wav
from .bpm import estimate_tempo
from .index import Track, track_filename, write_index
from .wsola import time_stretch


def cmd_prep(args) -> int:
    src, out = Path(args.src), Path(args.out)
    files = sorted(p for p in src.rglob("*") if p.suffix.lower() in AUDIO_EXTS)
    if not files:
        print(f"no audio files in {src}")
        return 1
    out.mkdir(parents=True, exist_ok=True)

    tracks = []
    for n, f in enumerate(files, start=1):
        name = track_filename(n)
        wav = out / name
        convert_to_device_wav(f, wav)
        samples, sr = load_mono(wav)
        t = estimate_tempo(samples, sr)
        tracks.append(Track(file=name, bpm=t.bpm, confidence=t.confidence,
                            first_beat_s=t.first_beat_s,
                            duration_s=round(len(samples) / sr, 2), title=f.stem))
        print(f"{name}  {t.bpm:6.2f} BPM  conf {t.confidence:5.2f}  {f.name}")

    print(f"wrote {write_index(out, tracks)}")
    return 0


def cmd_analyze(args) -> int:
    for f in args.files:
        samples, sr = load_mono(Path(f))
        t = estimate_tempo(samples, sr)
        print(f"{t.bpm:6.2f} BPM  conf {t.confidence:5.2f}  first beat {t.first_beat_s:.3f}s  {f}")
    return 0


def cmd_stretch(args) -> int:
    sr, data = wavfile.read(args.input)
    x = data.astype("float32") / 32768.0
    save_wav(Path(args.output), time_stretch(x, args.ratio), sr)
    return 0


def main() -> int:
    p = argparse.ArgumentParser(prog="music_prep", description="Prepare music for the Team 40 player")
    sub = p.add_subparsers(dest="cmd", required=True)

    s = sub.add_parser("prep", help="convert a folder of songs and write INDEX.CSV for the SD card")
    s.add_argument("src")
    s.add_argument("out")
    s.set_defaults(func=cmd_prep)

    s = sub.add_parser("analyze", help="print the tempo of WAV files")
    s.add_argument("files", nargs="+")
    s.set_defaults(func=cmd_analyze)

    s = sub.add_parser("stretch", help="WSOLA tempo change of a WAV file (ratio > 1 is faster)")
    s.add_argument("input")
    s.add_argument("output")
    s.add_argument("ratio", type=float)
    s.set_defaults(func=cmd_stretch)

    args = p.parse_args()
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
