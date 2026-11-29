import sys
import unittest
from pathlib import Path
from unittest.mock import MagicMock, Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
from upload_reset import install_windows_reset, touch_windows_port


class FakeEnvironment:
    def __init__(self, board="uno_r4_wifi", protocol="sam-ba"):
        self.values = {"$BOARD": board, "$UPLOAD_PROTOCOL": protocol,
                       "$UPLOAD_PORT": "COM5"}
        self.methods = {}

    def subst(self, value):
        return self.values.get(value, value)

    def AddMethod(self, method, name):
        self.methods[name] = method


class UploadResetTests(unittest.TestCase):
    def test_reset_opens_and_closes_without_changing_dtr(self):
        factory, sleep = MagicMock(), Mock()
        touch_windows_port("COM5", 1200, factory, sleep)
        factory.assert_called_once_with(port="COM5", baudrate=1200)
        factory.return_value.__enter__.assert_called_once()
        factory.return_value.__exit__.assert_called_once_with(None, None, None)
        factory.return_value.setDTR.assert_not_called()
        factory.return_value.__enter__.return_value.setDTR.assert_not_called()
        sleep.assert_called_once_with(0.4)

    def test_busy_port_is_reported_not_silently_ignored(self):
        factory = Mock(side_effect=OSError("access denied"))
        sleep = Mock()
        with self.assertRaisesRegex(RuntimeError, "COM5.*access denied"):
            touch_windows_port("COM5", 1200, factory, sleep)
        sleep.assert_not_called()

    def test_install_has_no_serial_side_effects(self):
        env, factory, sleep = FakeEnvironment(), MagicMock(), Mock()
        self.assertTrue(install_windows_reset(env, "win32", factory, sleep))
        factory.assert_not_called()
        sleep.assert_not_called()
        self.assertEqual(list(env.methods), ["TouchSerialPort"])
        env.methods["TouchSerialPort"](env, "$UPLOAD_PORT", 1200)
        factory.assert_called_once_with(port="COM5", baudrate=1200)

    def test_other_platforms_boards_and_protocols_unchanged(self):
        for host, board, protocol in [("linux", "uno_r4_wifi", "sam-ba"),
                                      ("win32", "esp32dev", "sam-ba"),
                                      ("win32", "uno_r4_wifi", "cmsis-dap")]:
            with self.subTest(host=host, board=board, protocol=protocol):
                env, factory = FakeEnvironment(board, protocol), MagicMock()
                self.assertFalse(install_windows_reset(env, host, factory, Mock()))
                self.assertFalse(env.methods)
                factory.assert_not_called()


if __name__ == "__main__":
    unittest.main()
