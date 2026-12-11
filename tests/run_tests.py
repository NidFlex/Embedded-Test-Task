"""Run the parser tests without pytest: py tests/run_tests.py"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))

import test_can_parser as t

CASES = [
    t.test_sample_log,
    t.test_inline_comments_are_tolerated,
    t.test_other_ids_ignored,
    t.test_simultaneous_press_is_bitmask,
    t.test_short_dlc_and_unknown_bit,
]


def main():
    failed = 0
    for fn in CASES:
        try:
            fn()
            print("PASS", fn.__name__)
        except AssertionError as e:
            failed += 1
            print("FAIL", fn.__name__, e)
    print(f"\n{len(CASES) - failed} passed, {failed} failed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())