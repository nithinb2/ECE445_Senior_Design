from dataclasses import dataclass

from .index import Track

MAX_STRETCH = 0.10
MULTIPLIERS = (1.0, 0.5, 2.0)


@dataclass
class Match:
    track: Track
    multiplier: float
    ratio: float


def effective_bpm(track: Track, multiplier: float) -> float:
    return track.bpm * multiplier


def pick_track(tracks: list[Track], cadence_spm: float, exclude: str | None = None) -> Match | None:
    """Closest track to the cadence (allowing half/double time) that WSOLA can reach within ±10%."""
    best = None
    for t in tracks:
        if t.file == exclude:
            continue
        for m in MULTIPLIERS:
            ratio = cadence_spm / effective_bpm(t, m)
            if abs(ratio - 1.0) <= MAX_STRETCH and (best is None or abs(ratio - 1) < abs(best.ratio - 1)):
                best = Match(track=t, multiplier=m, ratio=ratio)
    return best


def update_ratio(match: Match, cadence_spm: float) -> float | None:
    """New stretch ratio for the current track, or None when the device should switch tracks."""
    ratio = cadence_spm / effective_bpm(match.track, match.multiplier)
    return ratio if abs(ratio - 1.0) <= MAX_STRETCH else None
