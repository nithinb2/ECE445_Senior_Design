import numpy as np
import pytest

from music_prep.bpm import estimate_tempo
from music_prep.wsola import time_stretch
from synth import SR, drum_loop


@pytest.mark.parametrize("ratio", [0.90, 1.05, 1.10])
def test_length_and_tempo(ratio):
    x = drum_loop(160.0, seconds=20.0)
    y = time_stretch(x, ratio)
    assert abs(len(y) / len(x) - 1 / ratio) < 0.01
    est = estimate_tempo(y, SR).bpm
    assert min(abs(est - 160.0 * ratio * f) for f in (0.5, 1, 2)) <= 1.0


def test_stereo_shape():
    x = np.stack([drum_loop(140.0, 5.0), drum_loop(140.0, 5.0, seed=1)], axis=1)
    assert time_stretch(x, 1.05).shape[1] == 2
