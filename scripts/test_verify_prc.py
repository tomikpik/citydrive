"""Unit tests for the structural validator; no Palm toolchain required."""
import struct
import unittest

from verify_prc import validate


def sample():
    entries = [(b"code", 0), (b"code", 1), (b"tFRM", 1000)]
    buffer = bytearray(78 + len(entries) * 10 + len(entries))
    buffer[:9] = b"HelloPalm"
    struct.pack_into(">H", buffer, 32, 1)
    buffer[60:68] = b"applHpM1"
    struct.pack_into(">H", buffer, 76, len(entries))
    for i, (kind, ident) in enumerate(entries):
        struct.pack_into(">4sHI", buffer, 78 + i * 10,
                         kind, ident, 78 + len(entries) * 10 + i)
    return buffer


class VerifyPrcTest(unittest.TestCase):
    def test_valid(self):
        self.assertEqual(len(validate(sample(), "HelloPalm", "HpM1")), 3)

    def test_missing_code(self):
        data = sample()
        data[88:92] = b"data"
        with self.assertRaisesRegex(ValueError, "missing executable"):
            validate(data, "HelloPalm", "HpM1")

    def test_bad_offset(self):
        data = sample()
        struct.pack_into(">I", data, 84, 0)
        with self.assertRaisesRegex(ValueError, "invalid offset"):
            validate(data, "HelloPalm", "HpM1")

    def test_wrong_creator(self):
        with self.assertRaisesRegex(ValueError, "unexpected database identity"):
            validate(sample(), "HelloPalm", "Nope")

    def test_truncated(self):
        with self.assertRaisesRegex(ValueError, "truncated"):
            validate(sample()[:50], "HelloPalm", "HpM1")


if __name__ == "__main__":
    unittest.main()
