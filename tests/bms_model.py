"""Python-модель логики аварий из src/bms_task.c.

Повторяет алгоритм, но не компилирует и не тестирует сам C-код.
Назначение: исполняемая спецификация критериев приёмки и защита
от регрессий при изменении логики на C.

Принято соглашение: 1 тик FreeRTOS = 1 мс, поэтому pdMS_TO_TICKS
в модели соответствует умножению на единицу.
"""

MIN_MV = 2500          # нижний порог напряжения ячейки, мВ
MAX_MV = 4200          # верхний порог напряжения ячейки, мВ
DEBOUNCE = 3           # сколько подряд плохих замеров подтверждают аварию
HYST_MV = 50           # гистерезис: настолько надо уйти внутрь диапазона для снятия
GOOD_TO_CLEAR = 3      # сколько подряд хороших замеров снимают аварию
STALE_MS = 500         # нет свежих данных дольше этого -> авария
GRACE_MS = 1000        # столько ждём первый кадр после старта задачи
ALARM_REPEAT_MS = 100  # период повтора тревожных кадров, пока авария активна
SAT = 0xFF             # насыщение счётчика, чтобы uint8_t не завернулся в ноль

UNDER, OVER, STALE = 0x01, 0x02, 0x04  # биты причины аварии


class Cell:
    """Состояние одной ячейки, повторяет cell_t из bms_task.c."""

    def __init__(self):
        self.mv = 0
        self.last_tick = 0
        self.valid = False   # хоть один кадр по этой ячейке получен
        self.bad_cnt = 0
        self.good_cnt = 0
        self.reason = 0
        self.fault = False


class Bms:
    """Модель задачи BMS: приём кадров, пороги, свежесть, вывод тревоги."""

    def __init__(self):
        self.cells = [Cell() for _ in range(4)]
        self.alarm = False
        self.transitions = []   # история переключений аварии: (тик, "ON"/"OFF")
        self.tx = []            # история отправленных кадров: (тик, ID)
        self.start = 0
        self.last_tx = 0

    def feed(self, can_id, data, now):
        """Аналог parse_cell_voltage: разбираем Big-Endian, шаг 1 мВ."""
        if can_id == 0x1A0:
            base = 0
        elif can_id == 0x1A1:
            base = 2
        else:
            return
        if len(data) < 4:
            return
        v0 = (data[0] << 8) | data[1]
        v1 = (data[2] << 8) | data[3]
        self._on_sample(base, v0, now)
        self._on_sample(base + 1, v1, now)

    def _on_sample(self, i, mv, now):
        """Аналог cell_on_sample: антидребезг с насыщением и гистерезис."""
        c = self.cells[i]
        c.mv = mv
        c.last_tick = now
        c.valid = True
        c.reason &= ~STALE & 0xFF   # свежие данные снимают признак устаревания

        if mv < MIN_MV or mv > MAX_MV:
            if c.bad_cnt < SAT:
                c.bad_cnt += 1
            c.good_cnt = 0
            r = UNDER if mv < MIN_MV else OVER
            if c.bad_cnt >= DEBOUNCE:
                c.fault = True
                c.reason = r
            elif c.fault:
                # авария уже защёлкнута, причину не теряем
                c.reason |= r
        else:
            if c.good_cnt < SAT:
                c.good_cnt += 1
            c.bad_cnt = 0
            # снимаем только если значение ушло внутрь диапазона на HYST_MV
            if (c.fault and c.good_cnt >= GOOD_TO_CLEAR
                    and MIN_MV + HYST_MV <= mv <= MAX_MV - HYST_MV):
                c.fault = False
                c.reason = 0

    def step(self, now):
        """Аналог одного витка задачи: cells_check_stale плюс alarm_output."""
        for c in self.cells:
            if c.valid:
                expired = (now - c.last_tick) > STALE_MS
            else:
                expired = (now - self.start) > GRACE_MS
            if expired:
                c.fault = True
                c.reason |= STALE
            elif (c.reason == 0 and c.bad_cnt == 0
                    and MIN_MV <= c.mv <= MAX_MV):
                # снимаем аварию устаревания только если значение реально в диапазоне
                c.fault = False

        any_fault = any(c.fault for c in self.cells)
        if any_fault and not self.alarm:
            self.alarm = True
            self.transitions.append((now, "ON"))
            self.tx.append((now, 0x7F0))
            self.tx.append((now, 0x7F1))
            self.last_tx = now
        elif not any_fault and self.alarm:
            self.alarm = False
            self.transitions.append((now, "OFF"))
            self.tx.append((now, 0x7F0))   # кадр снятия аварии
        elif any_fault and (now - self.last_tx) >= ALARM_REPEAT_MS:
            # повтор, чтобы потеря одного кадра не спрятала аварию
            self.tx.append((now, 0x7F0))
            self.tx.append((now, 0x7F1))
            self.last_tx = now

    def status_byte0(self):
        """Маска undervoltage из кадра 0x7F0."""
        return sum(1 << i for i, c in enumerate(self.cells) if c.reason & UNDER)

    def status_byte1(self):
        """Маска overvoltage из кадра 0x7F0."""
        return sum(1 << i for i, c in enumerate(self.cells) if c.reason & OVER)

    def status_byte2(self):
        """Маска устаревших данных из кадра 0x7F0."""
        return sum(1 << i for i, c in enumerate(self.cells) if c.reason & STALE)


def be(mv):
    """Кодируем напряжение в два байта Big-Endian, шаг 1 мВ."""
    return [(mv >> 8) & 0xFF, mv & 0xFF]


def healthy(bms, now, skip_1a1=False):
    """Подаём здоровые 3700 мВ на все четыре ячейки и делаем виток задачи."""
    bms.feed(0x1A0, be(3700) + be(3700), now)
    if not skip_1a1:
        bms.feed(0x1A1, be(3700) + be(3700), now)
    bms.step(now)