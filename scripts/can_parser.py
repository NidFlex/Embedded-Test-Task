#!/usr/bin/env python3
"""Разбор сырого CAN-лога рулевого блока кнопок: события нажатия и отпускания."""
import argparse
import re
import sys
from typing import Iterable, Iterator, Tuple

# Строка лога: время | ID | DLC | байты. Комментарии в конце строки не мешают,
# потому что группа байтов останавливается на первом не-hex символе.
LINE_RE = re.compile(
    r"(?P<time>[\d:.]+)\s*\|\s*ID:\s*(?P<id>0x[0-9A-Fa-f]+)\s*\|"
    r"\s*(?P<dlc>\d+)\s*\|\s*(?P<data>[0-9A-Fa-f ]+)"
)

# Байт 0 это битовая маска. Кнопка 1 на бите 0, кнопка 2 на бите 2.
# Бит 1 в логе не встречался, вероятно занят третьей кнопкой.
BUTTON_NAMES = {0: "Кнопка 1", 2: "Кнопка 2"}


def bits(mask: int) -> set:
    """Номера установленных битов маски."""
    return {i for i in range(8) if mask & (1 << i)}


def button_name(bit: int) -> str:
    """Имя кнопки, для неизвестных битов отдаём номер бита, чтобы не терять данные."""
    return BUTTON_NAMES.get(bit, f"Кнопка bit{bit}")


def iter_events(lines: Iterable[str], can_id: int = 0x205) -> Iterator[Tuple[str, str, int]]:
    """Отдаём (время, 'press'|'release', бит) на каждое изменение маски.

    Кадр идёт каждые 50 мс независимо от нажатий, это периодический статус,
    поэтому события детектируем по фронтам, сравнивая с предыдущим кадром.
    """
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
            # первый кадр задаёт исходное состояние, событий по нему не печатаем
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
    """Формат вывода по ТЗ: [Время] Событие: Нажата/Отпущена кнопка X."""
    verb = "Нажата" if kind == "press" else "Отпущена"
    return f"[{ts}] Событие: {verb} {button_name(bit)}"


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Парсер CAN-лога кнопок руля")
    ap.add_argument("log", help="путь к сырому CAN-логу")
    ap.add_argument("--id", default="0x205", help="какой CAN ID смотреть, по умолчанию 0x205")
    args = ap.parse_args(argv)
    try:
        with open(args.log, "r", encoding="utf-8", errors="replace") as f:
            for ts, kind, bit in iter_events(f, int(args.id, 16)):
                print(format_event(ts, kind, bit))
    except OSError as e:
        print(f"ошибка: {e}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())