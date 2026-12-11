#!/usr/bin/env python3
"""Parse a raw steering-wheel CAN log and report button press/release events."""
import argparse
import re
import sys
from typing import Iterable, Iterator, Tuple

LINE_RE = re.compile(
    r"(?P<time>[\d:.]+)\s*\|\s*ID:\s*(?P<id>0x[0-9A-Fa-f]+)\s*\|"
    r"\s*(?P<dlc>\d+)\s*\|\s*(?P<data>[0-9A-Fa-f ]+)"
)

BUTTON_NAMES = {0: "Кнопка 1", 2: "Кнопка 2"}


def bits(mask: int) -> set:
    return {i for i in range(8) if mask & (1 << i)}


def button_name(bit: int) -> str:
    return BUTTON_NAMES.get(bit, f"Кнопка bit{bit}")


def iter_events(lines: Iterable[str], can_id: int = 0x205) -> Iterator[Tuple[str, str, int]]:
    """Yield (timestamp, 'press'|'release', bit) for every mask transition."""
    prev = None
    for line in lines:
        m = LINE_RE.match(line.strip())
        if not m:
            continue
        if int(m.group("id"), 16) != can_id:
            continue
        raw = m.group("data").split()
        if not raw:
            continue
        mask = int(raw[0], 16)
        ts = m.group("time")
        if prev is None:
            prev = mask
            continue
        if mask == prev:
            continue
        for bit in sorted(bits(mask) - bits(prev)):
            yield ts, "press", bit
        for bit in sorted(bits(prev) - bits(mask)):
            yield ts, "release", bit
        prev = mask


def format_event(ts: str, kind: str, bit: int) -> str:
    verb = "Нажата" if kind == "press" else "Отпущена"
    return f"[{ts}] Событие: {verb} {button_name(bit)}"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="CAN button log parser")
    ap.add_argument("log", help="path to raw CAN log")
    ap.add_argument("--id", default="0x205", help="CAN ID to watch (default 0x205)")
    args = ap.parse_args(argv)
    try:
        with open(args.log, "r", encoding="utf-8", errors="replace") as f:
            for ts, kind, bit in iter_events(f, int(args.id, 16)):
                print(format_event(ts, kind, bit))
    except OSError as e:
        print(f"error: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
EOF

cat > tests/conftest.py << 'EOF'
import pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "scripts"))
EOF

cat > tests/test_can_parser.py << 'EOF'
import pathlib
from can_parser import iter_events, bits

LOG = pathlib.Path(__file__).resolve().parents[1] / "logs" / "sample_can_log.txt"

EXPECTED = [
    ("12:00:01.100", "press", 0),
    ("12:00:01.200", "release", 0),
    ("12:00:01.400", "press", 2),
    ("12:00:01.500", "press", 0),
    ("12:00:01.600", "release", 0),
    ("12:00:01.600", "release", 2),
]


def test_sample_log():
    assert list(iter_events(LOG.read_text(encoding="utf-8").splitlines())) == EXPECTED


def test_inline_comments_are_tolerated():
    lines = [l + "  <-- comment" for l in LOG.read_text(encoding="utf-8").splitlines()]
    assert list(iter_events(lines)) == EXPECTED


def test_other_ids_ignored():
    lines = ["12:00:09.000 | ID: 0x300 | 8 | FF 00 00 00 00 00 00 00"]
    assert list(iter_events(lines)) == []


def test_simultaneous_press_is_bitmask():
    assert bits(0x05) == {0, 2}
    assert 0x01 | 0x04 == 0x05


def test_short_dlc_and_unknown_bit():
    lines = [
        "12:00:02.000 | ID: 0x205 | 4 | 00 00 00 00",
        "12:00:02.100 | ID: 0x205 | 4 | 02 00 00 00",
    ]
    assert list(iter_events(lines)) == [("12:00:02.100", "press", 1)]