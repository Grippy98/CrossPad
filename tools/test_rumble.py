"""Run python3 tools/test_rumble.py without hidapi or USB hardware."""

import unittest
from unittest.mock import Mock, call, patch

import rumble


def entry(path=b"one", serial="A", product="CrossPad"):
    return dict(path=path, serial_number=serial, product_string=product, vendor_id=0x303A, product_id=0x4010)


@patch("builtins.print")
@patch("rumble.time.sleep")
class RumbleTests(unittest.TestCase):
    def setUp(self):
        self.hid = Mock()
        self.hid.enumerate.return_value = [entry(), entry()]
        self.device = self.hid.device.return_value
        self.device.write.return_value = 5

    def test_dual(self, sleep, output):
        rumble.run(self.hid, 8, "dual")
        self.device.open_path.assert_called_once_with(b"one")
        self.assertEqual(self.device.write.call_args_list,
                         [call(bytes([8, 180, 180, 0, 0])), call(bytes([8, 0, 0, 0, 0]))] * 2)
        self.assertEqual(sleep.call_args_list, [call(0.5), call(0.6), call(0.5)])
        self.device.close.assert_called_once()

    def test_motors_and_serial(self, sleep, output):
        self.hid.enumerate.return_value += [entry(b"two", "B", "Xbox Wireless Bridge")]
        with self.assertRaisesRegex(SystemExit, "--serial"):
            rumble.run(self.hid, 3, "motors")
        self.hid.device.assert_not_called()
        rumble.run(self.hid, 3, "motors", "B")
        self.device.open_path.assert_called_once_with(b"two")
        reports = [c.args[0] for c in self.device.write.call_args_list]
        self.assertEqual(reports[::2], [bytes([3, 180, 0, 0, 0]), bytes([3, 0, 180, 0, 0]),
                                         bytes([3, 0, 0, 128, 0]), bytes([3, 0, 0, 0, 128])])
        self.assertEqual(reports[1::2], [bytes([3, 0, 0, 0, 0])] * 4)
        self.assertEqual(sleep.call_args_list, [call(0.65), call(0.6)] * 3 + [call(0.65)])

    def test_filters(self, sleep, output):
        self.hid.enumerate.return_value = [entry(product="Other"), dict(entry(), product_id=0x1234)]
        with self.assertRaises(SystemExit):
            rumble.run(self.hid, 1, "dual", "A")
        self.hid.device.assert_not_called()
        self.hid.enumerate.return_value = [entry(b"hid&col01#abc"), entry(b"hid&Col02#abc")]
        self.assertEqual(rumble.select_path(self.hid, 2, None), b"hid&Col02#abc")

    def test_interrupted_or_failed(self, sleep, output):
        for first_write, error in [(5, KeyboardInterrupt), (2, OSError), (OSError(), OSError)]:
            self.device.reset_mock()
            self.device.write.side_effect = [first_write, 5]
            sleep.side_effect = KeyboardInterrupt
            with self.assertRaises(error):
                rumble.run(self.hid, 6, "motors")
            self.device.write.assert_called_with(bytes([6, 0, 0, 0, 0]))
            self.device.close.assert_called_once()

    def test_failed_stop(self, sleep, output):
        self.device.write.side_effect = [5, 5, 5, -1, OSError()]
        with self.assertRaises(OSError):
            rumble.run(self.hid, 2, "dual")
        self.assertEqual(self.device.write.call_args_list[-2:], [call(bytes([2, 0, 0, 0, 0]))] * 2)
        self.device.close.assert_called_once()


if __name__ == "__main__":
    unittest.main()
