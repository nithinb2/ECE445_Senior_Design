import subprocess
from pathlib import Path

import wave

import numpy as np

SAMPLE_RATE = 44100
CHANNELS = 2
AUDIO_EXTS = {".mp3", ".wav", ".flac", ".m4a", ".aac", ".ogg", ".opus", ".wma", ".aiff", ".aif"}


def convert_to_device_wav(src: Path, dst: Path) -> None:
    """Decode any format ffmpeg reads into the 16-bit, 44.1 kHz stereo WAV the player expects."""
    dst.parent.mkdir(parents=True, exist_ok=True)
    cmd = [
        "ffmpeg", "-y", "-loglevel", "error", "-i", str(src),
        "-vn", "-map_metadata", "-1",
        "-ac", str(CHANNELS), "-ar", str(SAMPLE_RATE), "-sample_fmt", "s16",
        str(dst),
    ]
    subprocess.run(cmd, check=True)


def load_wav(path: Path) -> tuple[np.ndarray, int]:
    """Read a 16-bit PCM WAV as float32 in [-1, 1], shape (samples,) or (samples, channels)."""
    with wave.open(str(path), "rb") as w:
        if w.getsampwidth() != 2:
            raise ValueError(f"{path}: only 16-bit WAV is supported")
        sr, ch = w.getframerate(), w.getnchannels()
        data = np.frombuffer(w.readframes(w.getnframes()), dtype="<i2")
    x = data.astype(np.float32) / 32768.0
    return (x.reshape(-1, ch) if ch > 1 else x), sr


def load_mono(path: Path) -> tuple[np.ndarray, int]:
    x, sr = load_wav(path)
    return (x.mean(axis=1) if x.ndim == 2 else x), sr


def save_wav(path: Path, samples: np.ndarray, sr: int = SAMPLE_RATE) -> None:
    out = (np.clip(samples, -1.0, 1.0) * 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(out.shape[1] if out.ndim == 2 else 1)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes(out.tobytes())
