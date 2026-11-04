from dataclasses import dataclass

import numpy as np
from scipy import signal

ANALYSIS_SR = 11025
N_FFT = 512
HOP = 64
BPM_MIN = 60.0
BPM_MAX = 200.0
BPM_STEP = 0.05
PRIOR_CENTER = 120.0
PRIOR_OCTAVES = 1.0
FRAME_DELAY_S = (N_FFT / 2 + HOP) / ANALYSIS_SR


@dataclass
class TempoResult:
    bpm: float
    confidence: float
    first_beat_s: float


def onset_envelope(samples: np.ndarray, sr: int) -> tuple[np.ndarray, float]:
    """Spectral-flux onset strength. Returns (envelope, frames per second)."""
    if sr != ANALYSIS_SR:
        g = np.gcd(sr, ANALYSIS_SR)
        samples = signal.resample_poly(samples, ANALYSIS_SR // g, sr // g)
    _, _, spec = signal.stft(samples, fs=ANALYSIS_SR, nperseg=N_FFT, noverlap=N_FFT - HOP,
                             boundary=None, padded=False)
    mag = np.log1p(100.0 * np.abs(spec))
    flux = np.maximum(0.0, np.diff(mag, axis=1)).sum(axis=0)

    fps = ANALYSIS_SR / HOP
    win = int(round(0.5 * fps)) | 1
    flux = np.maximum(0.0, flux - np.convolve(flux, np.ones(win) / win, mode="same"))
    peak = flux.max()
    return (flux / peak if peak > 0 else flux), fps


def _autocorr(env: np.ndarray) -> np.ndarray:
    x = env - env.mean()
    n = 1 << int(np.ceil(np.log2(2 * len(x))))
    spec = np.fft.rfft(x, n)
    ac = np.fft.irfft(spec * np.conj(spec), n)[: len(x)]
    return ac / ac[0] if ac[0] > 0 else ac


def estimate_tempo(samples: np.ndarray, sr: int) -> TempoResult:
    env, fps = onset_envelope(samples, sr)
    ac = _autocorr(env)
    lags_idx = np.arange(len(ac))

    bpms = np.arange(BPM_MIN, BPM_MAX + BPM_STEP, BPM_STEP)
    period = 60.0 * fps / bpms
    score = np.zeros_like(bpms)
    for k, weight in zip(range(1, 5), (1.0, 0.5, 0.33, 0.25)):
        score += weight * np.interp(k * period, lags_idx, ac, right=0.0)

    prior = np.exp(-0.5 * (np.log2(bpms / PRIOR_CENTER) / PRIOR_OCTAVES) ** 2)
    weighted = score * prior
    best = int(np.argmax(weighted))
    bpm = float(bpms[best])

    spread = np.std(weighted)
    confidence = float((weighted[best] - np.median(weighted)) / spread) if spread > 0 else 0.0

    return TempoResult(bpm=round(bpm, 2),
                       confidence=round(confidence, 2),
                       first_beat_s=round(_beat_phase(env, fps, bpm), 3))


def _beat_phase(env: np.ndarray, fps: float, bpm: float) -> float:
    """Offset of the beat grid (seconds) that lines up best with onsets."""
    period = 60.0 * fps / bpm
    n_beats = int((len(env) - 1) / period)
    if n_beats < 1:
        return 0.0
    frames = np.arange(len(env))
    phases = np.arange(0.0, period, 0.5)
    sums = [np.interp(p + period * np.arange(n_beats), frames, env).sum() for p in phases]
    t = phases[int(np.argmax(sums))] / fps + FRAME_DELAY_S
    return float(t % (60.0 / bpm))
