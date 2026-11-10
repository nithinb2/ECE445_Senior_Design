"""Quick WSOLA demo: python demo.py [song.wav]"""
import sys
from pathlib import Path

from music_prep.audio import load_wav, save_wav
from music_prep.bpm import estimate_tempo
from music_prep.wsola import time_stretch

RATIOS = [0.90, 1.00, 1.10]


def same_octave(bpm: float, near: float) -> float:
    """Tempo estimates can jump by 2x; report the one closest to the expected tempo."""
    while bpm > near * 1.5:
        bpm /= 2
    while bpm < near / 1.5:
        bpm *= 2
    return bpm


def main() -> None:
    src = Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).parent / "demo" / "vibe_ace.wav")
    out_dir = src.parent / "out"
    out_dir.mkdir(exist_ok=True)

    x, sr = load_wav(src)
    base = estimate_tempo(x.mean(axis=1) if x.ndim == 2 else x, sr).bpm
    print(f"{src.name}: {len(x) / sr:.1f} s, {base:.1f} BPM\n")

    for r in RATIOS:
        y = time_stretch(x, r)
        out = out_dir / f"{src.stem}_x{r:.2f}.wav"
        save_wav(out, y, sr)
        bpm = same_octave(estimate_tempo(y.mean(axis=1) if y.ndim == 2 else y, sr).bpm, base * r)
        print(f"ratio {r:.2f}  {len(y) / sr:5.1f} s  {bpm:6.1f} BPM (expected {base * r:5.1f})  -> {out.name}")

    print("\nOpen the files in out/ to hear the tempo change with the pitch unchanged.")


if __name__ == "__main__":
    main()
