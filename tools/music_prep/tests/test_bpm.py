import pytest

from music_prep.bpm import estimate_tempo
from synth import SR, drum_loop


def octave_error(est: float, true: float) -> float:
    return min(abs(est - true * f) for f in (0.5, 1.0, 2.0))


@pytest.mark.parametrize("bpm", [90.0, 120.0, 128.0, 150.0, 165.5, 174.0, 185.0])
def test_tempo_within_1_bpm(bpm):
    result = estimate_tempo(drum_loop(bpm), SR)
    assert octave_error(result.bpm, bpm) <= 1.0, result


@pytest.mark.parametrize("offset", [0.05, 0.2, 0.4])
def test_first_beat_offset(offset):
    result = estimate_tempo(drum_loop(128.0, offset=offset), SR)
    period = 60.0 / result.bpm
    err = (result.first_beat_s - offset + period / 2) % period - period / 2
    assert abs(err) < 0.02, result
