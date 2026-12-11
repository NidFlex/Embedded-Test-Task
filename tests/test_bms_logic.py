"""Восемь сценариев приёмки логики тревоги BMS."""

from bms_model import Bms, be, healthy, OVER


def test_all_healthy_no_alarm():
    """Все ячейки в норме: аварии быть не должно."""
    b = Bms()
    for t in range(1, 101):
        healthy(b, t)
    assert b.alarm is False
    assert b.transitions == []


def test_startup_only_1a0_no_false_alarm():
    """На старте приходит только 0x1A0: ячейки 3 и 4 не должны считаться как 0 мВ."""
    b = Bms()
    for t in range(1, 11):
        healthy(b, t, skip_1a1=True)
    assert b.alarm is False
    assert b.transitions == []


def test_overvoltage_confirmed_after_three_frames():
    """Перенапряжение подтверждается ровно на третьем плохом замере подряд."""
    b = Bms()
    for t in range(1, 4):
        b.feed(0x1A0, be(4300) + be(3700), t)
        b.feed(0x1A1, be(3700) + be(3700), t)
        b.step(t)
    assert b.alarm is True
    assert b.transitions == [(3, "ON")]
    assert b.status_byte1() & 0x01


def test_sustained_overvoltage_never_drops_alarm():
    """Устойчивое перенапряжение 800 циклов: счётчик насыщается, авария не снимается.

    Регрессия на заворот uint8_t: без насыщения авария уходила в снято
    на 256, 512 и 768 кадре.
    """
    b = Bms()
    healthy(b, 0)
    b.transitions.clear()
    for t in range(1, 801):
        b.feed(0x1A0, be(4300) + be(3700), t)
        b.feed(0x1A1, be(3700) + be(3700), t)
        b.step(t)
    assert b.transitions == [(3, "ON")]
    assert b.cells[0].bad_cnt == 0xFF


def test_hysteresis_holds_alarm_at_boundary():
    """Дребезг на границе 4200/4300 не должен снимать защёлкнутую аварию."""
    b = Bms()
    healthy(b, 0)
    t = 0
    for _ in range(5):
        t += 1
        b.feed(0x1A0, be(4300) + be(3700), t)
        b.feed(0x1A1, be(3700) + be(3700), t)
        b.step(t)
    assert b.alarm is True
    b.transitions.clear()
    for _ in range(15):
        for mv in (4200, 4200, 4200, 4300):
            t += 1
            b.feed(0x1A0, be(mv) + be(3700), t)
            b.feed(0x1A1, be(3700) + be(3700), t)
            b.step(t)
    assert b.transitions == []
    assert b.alarm is True


def test_silent_bus_raises_stale():
    """Шина замолчала: через 500 мс поднимаем аварию устаревания по всем ячейкам."""
    b = Bms()
    healthy(b, 0)
    b.transitions.clear()
    for t in range(1, 700):
        b.step(t)
    assert b.alarm is True
    assert b.status_byte2() == 0x0F
    assert b.transitions[0][1] == "ON"


def test_real_recovery_clears_after_three_good():
    """Реальное восстановление: авария снимается после трёх хороших замеров."""
    b = Bms()
    healthy(b, 0)
    t = 0
    for _ in range(5):
        t += 1
        b.feed(0x1A0, be(4300) + be(3700), t)
        b.feed(0x1A1, be(3700) + be(3700), t)
        b.step(t)
    assert b.alarm is True
    for _ in range(3):
        t += 1
        healthy(b, t)
    assert b.alarm is False
    assert b.transitions[-1][1] == "OFF"


def test_bus_returns_with_bad_value_alarm_must_not_drop():
    """Шина вернулась сразу с опасным значением: авария не должна мигнуть в снято.

    Регрессия на условие снятия по устареванию: раньше хватало bad_cnt < DEBOUNCE,
    и при возврате связи с 4300 мВ тревога на пару кадров уходила.
    """
    b = Bms()
    healthy(b, 0)
    for t in range(1, 600):
        b.step(t)
    assert b.alarm is True
    assert b.status_byte2() == 0x0F
    b.transitions.clear()
    b.feed(0x1A0, be(4300) + be(3700), 600)
    b.feed(0x1A1, be(3700) + be(3700), 600)
    b.step(600)
    assert b.alarm is True
    assert b.transitions == []
    assert b.cells[0].reason & OVER