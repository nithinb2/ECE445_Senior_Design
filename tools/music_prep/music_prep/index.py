import csv
from dataclasses import dataclass, asdict
from pathlib import Path

INDEX_NAME = "INDEX.CSV"
FIELDS = ["file", "bpm", "confidence", "first_beat_s", "duration_s", "title"]


@dataclass
class Track:
    file: str
    bpm: float
    confidence: float
    first_beat_s: float
    duration_s: float
    title: str


def track_filename(n: int) -> str:
    """8.3-safe name so the firmware doesn't need FatFs long-filename support."""
    return f"TRK{n:03d}.WAV"


def write_index(out_dir: Path, tracks: list[Track]) -> Path:
    path = out_dir / INDEX_NAME
    with path.open("w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=FIELDS, lineterminator="\n")
        w.writeheader()
        for t in sorted(tracks, key=lambda t: t.bpm):
            w.writerow(asdict(t))
    return path


def read_index(out_dir: Path) -> list[Track]:
    path = out_dir / INDEX_NAME
    if not path.exists():
        return []
    with path.open(newline="") as f:
        return [Track(file=r["file"], bpm=float(r["bpm"]), confidence=float(r["confidence"]),
                      first_beat_s=float(r["first_beat_s"]), duration_s=float(r["duration_s"]),
                      title=r["title"])
                for r in csv.DictReader(f)]
