import pytest

from music_prep.index import Track
from music_prep.match import pick_track, update_ratio

LIB = [Track(f"TRK00{i}.WAV", bpm, 5.0, 0.0, 200.0, f"song{i}")
       for i, bpm in enumerate([84.0, 128.0, 160.0, 175.0], start=1)]


@pytest.mark.parametrize("cadence", [150.0, 170.0, 190.0])
def test_playback_within_1_bpm(cadence):
    m = pick_track(LIB, cadence)
    assert m is not None
    assert abs(m.track.bpm * m.multiplier * m.ratio - cadence) <= 1.0
    assert 0.90 <= m.ratio <= 1.10


def test_half_time_track_used():
    m = pick_track(LIB, 168.0)
    assert m.track.bpm == 84.0 and m.multiplier == 2.0


def test_switch_when_out_of_range():
    m = pick_track(LIB, 160.0)
    assert update_ratio(m, 162.0) is not None
    assert update_ratio(m, 200.0) is None
