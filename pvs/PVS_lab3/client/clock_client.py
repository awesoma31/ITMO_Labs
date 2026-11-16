from __future__ import annotations

import argparse
import datetime as dt
import sys
import threading
import time
from pathlib import Path

from textual import on, work
from textual.worker import get_current_worker
from textual.app import App, ComposeResult
from textual.containers import Horizontal, Vertical
from textual.widgets import Button, Digits, Footer, Header, Input, Label, RichLog, Select

import protocol

DEFAULT_BAUD = 57600
PING_TIMEOUT_S = 2.0
PING_RETRY_S = 3.0

class UartLogger:

    def __init__(self, path: Path) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        self.path = path
        self._file = path.open("a", encoding="utf-8", buffering=1)
        self._lock = threading.Lock()

    def write(self, direction: str, text: str) -> str:
        stamp = dt.datetime.now().strftime("%Y-%m-%d %H:%M:%S.%f")[:-3]
        entry = f"{stamp}  {direction}  {text}"
        with self._lock:
            self._file.write(entry + "\n")
        return entry

    def close(self) -> None:
        self._file.close()

class ClockClientApp(App):
    TITLE = "SDK-1.1M · Часы реального времени MCP79411"
    CSS = """
    Screen { layout: vertical; }
    #panels { height: auto; }
    .panel { border: round $accent; padding: 0 1; height: auto; }
    #stand { width: 1fr; }
    #control { width: 1fr; }
    #time { width: auto; }
    #state { text-style: bold; margin-top: 1; }
    #state.run { color: $success; }
    #state.stop { color: $warning; }
    #state.err, #link.err { color: $error; }
    #link.ok { color: $success; }
    .row { height: auto; margin-top: 1; }
    .row Button { margin-right: 1; min-width: 12; }
    .field-label { margin-top: 1; color: $text-muted; }
    #log { border: round $accent; height: 1fr; }
    """
    BINDINGS = [
        ("ctrl+q", "quit", "Выход"),
        ("f2", "ping", "Пинг"),
        ("f3", "get", "Запросить"),
        ("f4", "pc_time", "Время ПК"),
        ("f5", "send_set", "Установить"),
    ]

    def __init__(self, port, port_name: str, logger: UartLogger) -> None:
        super().__init__()
        self.port = port
        self.port_name = port_name
        self.logger = logger
        self.ping_sent_at: float | None = None
        self.link_ok = False

    def compose(self) -> ComposeResult:
        yield Header(show_clock=True)
        with Horizontal(id="panels"):
            with Vertical(id="stand", classes="panel"):
                yield Digits("--:--:--", id="time")
                yield Label("Дата: --/--/--", id="date")
                yield Label("День недели: —", id="weekday")
                yield Label("Состояние: нет данных", id="state")
                yield Label("Связь: подключение…", id="link")
            with Vertical(id="control", classes="panel"):
                yield Label("Время (ЧЧ:ММ:СС)", classes="field-label")
                yield Input(placeholder="12:00:00", id="in-time", max_length=8,
                            restrict=r"[0-9:]*")
                yield Label("Дата (ДД/ММ/ГГ)", classes="field-label")
                yield Input(placeholder="01/01/26", id="in-date", max_length=8,
                            restrict=r"[0-9/]*")
                yield Label("День недели", classes="field-label")
                yield Select([(name, i + 1) for i, name in enumerate(protocol.WEEKDAYS)],
                             id="in-wday", prompt="выберите день", allow_blank=True)
                with Horizontal(classes="row"):
                    yield Button("Время ПК", id="btn-now")
                    yield Button("По дате", id="btn-wday")
                    yield Button("Установить", id="btn-set", variant="primary")
                with Horizontal(classes="row"):
                    yield Button("Старт", id="btn-start", variant="success")
                    yield Button("Стоп", id="btn-stop", variant="warning")
                    yield Button("Запросить", id="btn-get")
                    yield Button("Пинг", id="btn-ping")
        yield RichLog(id="log", markup=False, wrap=False, max_lines=2000)
        yield Footer()

    def on_mount(self) -> None:
        self.sub_title = f"порт {self.port_name} · журнал {self.logger.path.name}"
        self.query_one("#stand").border_title = "Показания стенда"
        self.query_one("#control").border_title = "Установка часов"
        self.query_one("#log").border_title = f"Обмен по UART — {self.logger.path}"
        self.read_port()
        self.action_ping()
        self.set_interval(0.5, self.check_link)

    def send(self, body: str) -> None:
        data = protocol.frame(body)
        self.show_log(self.logger.write("TX", data.decode("ascii").rstrip()))
        try:
            self.port.write(data)
        except Exception as exc:
            self.set_link(False, f"ошибка записи: {exc}")

    @work(thread=True, exclusive=True)
    def read_port(self) -> None:
        worker = get_current_worker()
        while not worker.is_cancelled:
            try:
                raw = self.port.readline()
            except Exception as exc:
                self.call_from_thread(self.set_link, False, f"порт недоступен: {exc}")
                return
            if not raw:
                continue
            text = raw.decode("ascii", errors="replace").rstrip("\r\n")
            entry = self.logger.write("RX", text)
            self.call_from_thread(self.handle_line, text, entry)

    def handle_line(self, text: str, entry: str) -> None:
        self.show_log(entry)
        body, ok = protocol.unframe(text)
        if ok is False:
            self.show_log("      ^ неверная контрольная сумма, сообщение отброшено")
            return
        report = protocol.parse_time_report(body)
        if report is not None:
            self.show_report(report)
        elif body.startswith("PONG") or body.startswith("HELLO"):
            self.ping_sent_at = None
            self.set_link(True, body)
        elif body.startswith("OK"):
            self.notify(f"Стенд: {body}", timeout=3)
        elif body.startswith("ERR"):
            self.notify(f"Стенд сообщил об ошибке: {body}", severity="error", timeout=5)

    def check_link(self) -> None:
        if self.ping_sent_at is None:
            return
        waited = time.monotonic() - self.ping_sent_at
        if waited > PING_TIMEOUT_S:
            self.set_link(False, "стенд не отвечает на PING")
        if waited > PING_RETRY_S:
            self.action_ping()

    def show_log(self, entry: str) -> None:
        self.query_one("#log", RichLog).write(entry)

    def set_link(self, ok: bool, detail: str) -> None:
        self.link_ok = ok
        link = self.query_one("#link", Label)
        link.update(f"Связь: {'есть' if ok else 'нет'} ({detail})")
        link.set_class(ok, "ok")
        link.set_class(not ok, "err")

    def show_report(self, report: protocol.ClockReport) -> None:
        self.query_one("#time", Digits).update(report.time)
        self.query_one("#date", Label).update(f"Дата: {report.date}")
        self.query_one("#weekday", Label).update(f"День недели: {report.weekday_name}")
        state = self.query_one("#state", Label)
        state.update(f"Состояние: {report.state_text}")
        for name in ("run", "stop", "err"):
            state.set_class(report.state.lower() == name, name)

    def action_ping(self) -> None:
        self.ping_sent_at = time.monotonic()
        self.send("PING")

    def action_get(self) -> None:
        self.send("GET")

    def action_pc_time(self) -> None:
        now = dt.datetime.now()
        self.query_one("#in-time", Input).value = now.strftime("%H:%M:%S")
        self.query_one("#in-date", Input).value = now.strftime("%d/%m/%y")
        self.query_one("#in-wday", Select).value = now.isoweekday()

    def action_send_set(self) -> None:
        time_text = self.query_one("#in-time", Input).value.strip()
        date_text = self.query_one("#in-date", Input).value.strip()
        weekday = self.query_one("#in-wday", Select).value
        weekday = weekday if isinstance(weekday, int) else 0
        error = protocol.validate_datetime(time_text, date_text, weekday)
        if error:
            self.notify(error, severity="error", title="Неверные данные")
            return
        self.send(protocol.set_command(time_text, date_text, weekday))

    @on(Button.Pressed)
    def on_button(self, event: Button.Pressed) -> None:
        actions = {
            "btn-now": self.action_pc_time,
            "btn-wday": self.fill_weekday_from_date,
            "btn-set": self.action_send_set,
            "btn-start": lambda: self.send("START"),
            "btn-stop": lambda: self.send("STOP"),
            "btn-get": self.action_get,
            "btn-ping": self.action_ping,
        }
        action = actions.get(event.button.id or "")
        if action:
            action()

    def fill_weekday_from_date(self) -> None:
        date_text = self.query_one("#in-date", Input).value.strip()
        try:
            self.query_one("#in-wday", Select).value = protocol.weekday_for(date_text)
        except ValueError:
            self.notify("Сначала введите корректную дату ДД/ММ/ГГ", severity="warning")

def open_port(args: argparse.Namespace):
    if args.simulate:
        from simulator import SimulatedStand
        return SimulatedStand(), "модель стенда"
    import serial
    try:
        return serial.Serial(args.port, args.baud, timeout=0.2), args.port
    except serial.SerialException as exc:
        sys.exit(f"Не удалось открыть порт {args.port}: {exc}")

def main() -> None:
    parser = argparse.ArgumentParser(description="Клиент ЛР3 «Часы» для стенда SDK-1.1M")
    parser.add_argument("port", nargs="?", help="имя COM-порта стенда, например COM5")
    parser.add_argument("--baud", type=int, default=DEFAULT_BAUD, help="скорость UART (по умолчанию 57600)")
    parser.add_argument("--simulate", action="store_true", help="работать с моделью стенда вместо платы")
    parser.add_argument("--log", type=Path, help="файл журнала обмена")
    args = parser.parse_args()
    if not args.port and not args.simulate:
        parser.error("укажите COM-порт (или --simulate)")

    log_path = args.log or Path(__file__).with_name("logs") / f"uart_{dt.datetime.now():%Y%m%d_%H%M%S}.log"
    port, port_name = open_port(args)
    logger = UartLogger(log_path)
    try:
        ClockClientApp(port, port_name, logger).run()
    finally:
        port.close()
        logger.close()

if __name__ == "__main__":
    main()
