import asyncio
import tempfile
import time
import unittest
from pathlib import Path

import protocol
from simulator import SimulatedStand

class ProtocolTest(unittest.TestCase):
    def test_frame_and_checksum(self):
        self.assertEqual(protocol.frame("PING"), b"PING*10\r\n")
        self.assertEqual(protocol.unframe("PING*10\r\n"), ("PING", True))
        self.assertEqual(protocol.unframe("PING*11"), ("PING", False))
        self.assertEqual(protocol.unframe("PING"), ("PING", None))

    def test_parse_report(self):
        r = protocol.parse_time_report("TIME 12:34:56 12/11/26 4 RUN")
        self.assertEqual((r.time, r.date, r.weekday, r.state), ("12:34:56", "12/11/26", 4, "RUN"))
        self.assertEqual(r.weekday_name, "Четверг")
        r = protocol.parse_time_report("TIME --:--:-- --/--/-- 0 ERR I2C")
        self.assertEqual((r.state, r.fault, r.weekday_name), ("ERR", "I2C", "—"))
        self.assertIn("I2C", r.state_text)
        self.assertIsNone(protocol.parse_time_report("PONG CLOCK 1"))

    def test_validation(self):
        self.assertIsNone(protocol.validate_datetime("23:59:59", "29/02/24", 4))
        self.assertIsNotNone(protocol.validate_datetime("24:00:00", "01/01/26", 4))
        self.assertIsNotNone(protocol.validate_datetime("12:00:00", "29/02/25", 4))
        self.assertIsNotNone(protocol.validate_datetime("12:00:00", "01/01/26", 8))
        self.assertEqual(protocol.weekday_for("12/11/26"), 4)

class SimulatorTest(unittest.TestCase):
    def setUp(self):
        self.stand = SimulatedStand()

    def tearDown(self):
        self.stand.close()

    def exchange(self, body, raw=None, expect=None):
        self.stand.write(raw if raw is not None else protocol.frame(body))
        deadline = time.monotonic() + 2
        while time.monotonic() < deadline:
            line = self.stand.readline().decode()
            if not line:
                continue
            reply, ok = protocol.unframe(line)
            self.assertTrue(ok, line)
            if expect is None or reply.startswith(expect):
                return reply
        self.fail(f"нет ответа на {body}")

    def test_commands(self):
        self.assertEqual(self.exchange("PING", expect="PONG"), "PONG CLOCK 1")
        self.assertEqual(self.exchange("SET 10:20:30 01/02/03 5", expect="OK"), "OK SET")
        self.assertTrue(self.exchange("GET", expect="TIME").startswith("TIME 10:20:3"))
        self.assertEqual(self.exchange("STOP", expect="OK"), "OK STOP")
        self.assertTrue(self.exchange("GET", expect="TIME").endswith(" 5 STOP"))
        self.assertEqual(self.exchange("SET 25:00:00 01/02/03 5", expect="ERR"), "ERR SET FORMAT")
        self.assertEqual(self.exchange("x", raw=b"PING*00\r\n", expect="ERR"), "ERR CHECKSUM")
        self.assertEqual(self.exchange("FOO", expect="ERR"), "ERR UNKNOWN")

class UiTest(unittest.TestCase):
    def test_ui_with_simulator(self):
        from clock_client import ClockClientApp, UartLogger

        async def scenario(log_path):
            stand = SimulatedStand()
            logger = UartLogger(log_path)
            app = ClockClientApp(stand, "модель стенда", logger)
            async with app.run_test(size=(120, 40)) as pilot:
                await pilot.pause(1.0)
                link = str(app.query_one("#link").render())
                await pilot.click("#btn-now")
                app.query_one("#in-time").value = "08:15:00"
                await pilot.click("#btn-set")
                await pilot.pause(0.8)
                shown = str(app.query_one("#time").value)
                await pilot.click("#btn-stop")
                await pilot.pause(0.6)
                state = str(app.query_one("#state").render())
                app.save_screenshot(str(log_path.with_suffix(".svg")))
            stand.close()
            logger.close()
            return link, shown, state

        with tempfile.TemporaryDirectory() as tmp:
            log_path = Path(tmp) / "uart.log"
            link, shown, state = asyncio.run(scenario(log_path))
            log = log_path.read_text(encoding="utf-8")
        self.assertIn("есть", link)
        self.assertTrue(shown.startswith("08:15:0"), shown)
        self.assertIn("остановлены", state)
        self.assertIn("TX  PING*10", log)
        self.assertIn("RX  PONG CLOCK 1", log)
        self.assertIn("TX  SET 08:15:00", log)

if __name__ == "__main__":
    unittest.main()
