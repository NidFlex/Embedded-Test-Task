"""Пять проверок парсера CAN-лога."""

import pathlib
from can_parser import iter_events, bits

LOG = pathlib.Path(__file__).resolve().parents[1] / "logs" / "sample_can_log.txt"

# Эталон из ТЗ: на 01.500 кнопка 2 уже была нажата, поэтому событие по ней
# не дублируется, печатается только новое нажатие кнопки 1.
EXPECTED = [
    ("12:00:01.100", "press", 0),
    ("12:00:01.200", "release", 0),
    ("12:00:01.400", "press", 2),
    ("12:00:01.500", "press", 0),
    ("12:00:01.600", "release", 0),
    ("12:00:01.600", "release", 2),
]


def test_sample_log():
    """Вывод на примере из ТЗ совпадает с эталоном."""
    assert list(iter_events(LOG.read_text(encoding="utf-8").splitlines())) == EXPECTED


def test_inline_comments_are_tolerated():
    """Комментарии вида <-- Нажата кнопка 1 в конце строки не ломают разбор."""
    lines = [l + "  <-- comment" for l in LOG.read_text(encoding="utf-8").splitlines()]
    assert list(iter_events(lines)) == EXPECTED


def test_other_ids_ignored():
    """Чужие ID игнорируем."""
    lines = ["12:00:09.000 | ID: 0x300 | 8 | FF 00 00 00 00 00 00 00"]
    assert list(iter_events(lines)) == []


def test_simultaneous_press_is_bitmask():
    """Одновременное нажатие это побитовое ИЛИ, а не отдельный код."""
    assert bits(0x05) == {0, 2}
    assert 0x01 | 0x04 == 0x05


def test_short_dlc_and_unknown_bit():
    """Короткий DLC обрабатывается, неизвестный бит не теряется."""
    lines = [
        "12:00:02.000 | ID: 0x205 | 4 | 00 00 00 00",
        "12:00:02.100 | ID: 0x205 | 4 | 02 00 00 00",
    ]
    assert list(iter_events(lines)) == [("12:00:02.100", "press", 1)]