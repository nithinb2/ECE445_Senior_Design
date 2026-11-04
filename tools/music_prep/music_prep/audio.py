import subprocess
from pathlib import Path

import numpy as np
from scipy.io import wavfile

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


def load_mono(path: Path) -> tuple[np.ndarray, int]:
    """Read a WAV file as float32 mono in [-1, 1]."""
    sr, data = wavfile.read(path)
    if data.dtype == np.int16:
        data = data.astype(np.float32) / 32768.0
    elif data.dtype == np.int32:
        data = data.astype(np.float32) / 2147483648.0
    else:
        data = data.astype(np.float32)
    if data.ndim == 2:
        data = data.mean(axis=1)
    return data, sr


def save_wav(path: Path, samples: np.ndarray, sr: int = SAMPLE_RATE) -> None:
    out = np.clip(samples, -1.0, 1.0)
    wavfile.write(path, sr, (out * 32767).astype(np.int16))
