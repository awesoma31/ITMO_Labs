from __future__ import annotations

import datetime as _dt
from dataclasses import dataclass

WEEKDAYS = ["Понедельник", "Вторник", "Среда", "Четверг", "Пятница", "Суббота", "Воскресенье"]

STATE_TITLES = {"RUN": "часы идут", "STOP": "часы остановлены", "ERR": "ошибка"}
FAULT_TITLES = {
    "I2C": "часы не отвечают по I2C",
    "OSC": "генератор не запускается",
    "DATA": "недопустимые значения в регистрах",
}

def checksum(body: str) -> int:
    value = 0
    for byte in body.encode("ascii"):
        value ^= byte
    return value

def frame(body: str) -> bytes:
    return f"{body}*{checksum(body):02X}\r\n".encode("ascii")

def unframe(line: str) -> tuple[str, bool | None]:
    line = line.strip()
    mark = line.rfind("*")
    if mark < 0:
        return line, None
    body, tail = line[:mark], line[mark + 1:]
    try:
        ok = len(tail) == 2 and int(tail, 16) == checksum(body)
    except (ValueError, UnicodeEncodeError):
        ok = False
    return body, ok

@dataclass(frozen=True)
class ClockReport:
    time: str
    date: str
    weekday: int
    state: str
    fault: str = ""

    @property
    def weekday_name(self) -> str:
        return WEEKDAYS[self.weekday - 1] if 1 <= self.weekday <= 7 else "—"

    @property
    def state_text(self) -> str:
        text = STATE_TITLES.get(self.state, self.state)
        if self.state == "ERR" and self.fault:
            text += f": {FAULT_TITLES.get(self.fault, self.fault)}"
        return text

def parse_time_report(body: str) -> ClockReport | None:
    parts = body.split()
    if len(parts) not in (5, 6) or parts[0] != "TIME" or not parts[3].isdigit():
        return None
    return ClockReport(parts[1], parts[2], int(parts[3]), parts[4], parts[5] if len(parts) == 6 else "")

def validate_datetime(time_text: str, date_text: str, weekday: int) -> str | None:
    try:
        _dt.datetime.strptime(time_text, "%H:%M:%S")
    except ValueError:
        return "Время должно быть в формате ЧЧ:ММ:СС"
    try:
        _dt.datetime.strptime(date_text, "%d/%m/%y")
    except ValueError:
        return "Дата должна быть в формате ДД/ММ/ГГ и существовать в календаре"
    if not 1 <= weekday <= 7:
        return "День недели — от 1 (Пн) до 7 (Вс)"
    return None

def set_command(time_text: str, date_text: str, weekday: int) -> str:
    return f"SET {time_text} {date_text} {weekday}"

def weekday_for(date_text: str) -> int:
    return _dt.datetime.strptime(date_text, "%d/%m/%y").isoweekday()
