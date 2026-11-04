import numpy as np

FRAME = 1024
SYN_HOP = FRAME // 2
TOLERANCE = 256


def time_stretch(x: np.ndarray, ratio: float) -> np.ndarray:
    """WSOLA tempo change. ratio > 1 plays faster (shorter output), pitch unchanged.

    x is (samples,) or (samples, channels). The device range is 0.90-1.10.
    """
    stereo = x.ndim == 2
    x2 = x if stereo else x[:, None]
    mono = x2.mean(axis=1)

    win = np.hanning(FRAME).astype(np.float32)
    ana_hop = SYN_HOP * ratio
    n_frames = int((len(mono) - FRAME - TOLERANCE) / ana_hop)
    if n_frames < 2:
        return x.copy()

    out = np.zeros((n_frames * SYN_HOP + FRAME, x2.shape[1]), dtype=np.float32)
    norm = np.zeros(len(out), dtype=np.float32)

    prev = 0
    for i in range(n_frames):
        target = int(round(i * ana_hop))
        if i == 0:
            pos = target
        else:
            natural = mono[prev + SYN_HOP: prev + SYN_HOP + FRAME]
            lo = max(0, target - TOLERANCE)
            hi = min(len(mono) - FRAME, target + TOLERANCE)
            pos = lo + _best_offset(natural, mono[lo: hi + FRAME])
        o = i * SYN_HOP
        out[o: o + FRAME] += x2[pos: pos + FRAME] * win[:, None]
        norm[o: o + FRAME] += win
        prev = pos

    out /= np.maximum(norm, 1e-6)[:, None]
    return out if stereo else out[:, 0]


def _best_offset(ref: np.ndarray, region: np.ndarray) -> int:
    """Offset in region where a FRAME-long window best matches ref (normalised cross-correlation)."""
    n = len(region) - len(ref) + 1
    if n <= 1:
        return 0
    corr = np.correlate(region, ref, mode="valid")
    energy = np.sqrt(np.convolve(region ** 2, np.ones(len(ref)), mode="valid")) + 1e-9
    return int(np.argmax(corr / energy))
