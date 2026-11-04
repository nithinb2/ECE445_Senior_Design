import numpy as np

SR = 44100


def drum_loop(bpm: float, seconds: float = 30.0, sr: int = SR, offset: float = 0.0, seed: int = 0) -> np.ndarray:
    """Kick on every beat, snare on 2 and 4, hats on eighths, plus a little noise."""
    rng = np.random.default_rng(seed)
    n = int(seconds * sr)
    out = 0.02 * rng.standard_normal(n).astype(np.float32)
    beat = 60.0 / bpm

    t = np.arange(int(0.15 * sr)) / sr
    kick = np.sin(2 * np.pi * (60 + 90 * np.exp(-t * 30)) * t) * np.exp(-t * 18)
    snare = rng.standard_normal(len(t)) * np.exp(-t * 25) * 0.5
    hat = rng.standard_normal(int(0.03 * sr)) * np.exp(-np.arange(int(0.03 * sr)) / sr * 120) * 0.2

    def place(sound, time):
        i = int(time * sr)
        if i < n:
            j = min(n, i + len(sound))
            out[i:j] += sound[: j - i]

    k = 0
    while offset + k * beat < seconds:
        tb = offset + k * beat
        place(kick, tb)
        if k % 2 == 1:
            place(snare, tb)
        place(hat, tb)
        place(hat, tb + beat / 2)
        k += 1
    return out / np.max(np.abs(out))
