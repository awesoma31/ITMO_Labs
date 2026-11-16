from __future__ import annotations

import datetime as dt
import queue
import threading
import time

import protocol

class SimulatedStand:
    def __init__(self) -> None:
        self._out: queue.Queue[bytes] = queue.Queue()
        self._lock = threading.Lock()
        self._base = dt.datetime.now().replace(microsecond=0)
        self._base_mono = time.monotonic()
        self._weekday_shift = 0
        self._running = True
        self._frozen: dt.datetime | None = None
        self._last_report = ""
        self._closed = threading.Event()
        self._rx = b""
        self._ticker = threading.Thread(target=self._tick, daemon=True)
        self._send("HELLO CLOCK 1")
        self._ticker.start()

    def _now(self) -> dt.datetime:
        if self._frozen is not None:
            return self._frozen
        return self._base + dt.timedelta(seconds=int(time.monotonic() - self._base_mono))

    def _report(self) -> str:
        now = self._now()
        weekday = (now.isoweekday() - 1 + self._weekday_shift) % 7 + 1
        state = "RUN" if self._running else "STOP"
        return f"TIME {now:%H:%M:%S} {now:%d/%m/%y} {weekday} {state}"

    def _tick(self) -> None:
        while not self._closed.wait(0.05):
            with self._lock:
                report = self._report()
                if report != self._last_report:
                    self._last_report = report
                    self._send(report)

    def _send(self, body: str) -> None:
        self._out.put(protocol.frame(body))

    def _handle(self, line: str) -> None:
        body, ok = protocol.unframe(line)
        if not body:
            return
        if ok is False:
            self._send("ERR CHECKSUM")
            return
        parts = body.split()
        with self._lock:
            if parts == ["PING"]:
                self._send("PONG CLOCK 1")
            elif parts == ["GET"]:
                self._send(self._report())
            elif parts[0] == "SET":
                self._handle_set(parts)
            elif parts in (["START"], ["STOP"]):
                self._set_running(parts[0] == "START")
                self._send(f"OK {parts[0]}")
            else:
                self._send("ERR UNKNOWN")

    def _handle_set(self, parts: list[str]) -> None:
        if len(parts) != 4 or not parts[3].isdigit() or \
                protocol.validate_datetime(parts[1], parts[2], int(parts[3])) is not None:
            self._send("ERR SET FORMAT")
            return
        new = dt.datetime.strptime(f"{parts[2]} {parts[1]}", "%d/%m/%y %H:%M:%S")
        self._weekday_shift = (int(parts[3]) - new.isoweekday()) % 7
        self._base, self._base_mono = new, time.monotonic()
        self._frozen = None
        self._running = True
        self._send("OK SET")

    def _set_running(self, run: bool) -> None:
        if run and self._frozen is not None:
            self._base, self._base_mono = self._frozen, time.monotonic()
            self._frozen = None
        elif not run and self._frozen is None:
            self._frozen = self._now()
        self._running = run

    def write(self, data: bytes) -> int:
        self._rx += data
        while b"\n" in self._rx:
            line, self._rx = self._rx.split(b"\n", 1)
            self._handle(line.decode("ascii", errors="replace"))
        return len(data)

    def readline(self) -> bytes:
        try:
            return self._out.get(timeout=0.2)
        except queue.Empty:
            return b""

    def close(self) -> None:
        self._closed.set()
