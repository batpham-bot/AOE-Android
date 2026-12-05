"""Synthetic format fixtures; no original game assets required."""
import struct
import tempfile
import unittest
import zlib
from pathlib import Path
from aoe_dat_tool import graphics_catalog, read_dat

def fixture():
    header = b"VER 3.7\0" + struct.pack("<HHHHH", 0, 0, 0, 0, 2)
    pointers = struct.pack("<II", 0, 1)
    graphic = bytearray(77)
    graphic[:4] = b"TEST"
    struct.pack_into("<i", graphic, 34, 1234)
    struct.pack_into("<H", graphic, 52, 1)
    graphic[56] = 1
    struct.pack_into("<HH", graphic, 57, 3, 8)
    struct.pack_into("<f", graphic, 65, 0.125)
    return header + pointers + graphic + bytes(16 + 8 * 12)

class DatTests(unittest.TestCase):
    def test_catalog(self):
        self.assertEqual(graphics_catalog(fixture()), [
            dict(index=1, name="TEST", slp=1234, frames=3, angles=8, frame_seconds=0.125)])
    def test_truncation(self):
        data = fixture()
        for length in range(8, len(data)):
            with self.subTest(length=length), self.assertRaises(ValueError):
                graphics_catalog(data[:length])
    def test_invalid_count(self):
        data = bytearray(fixture())
        struct.pack_into("<H", data, 8, 65535)
        with self.assertRaises(ValueError):
            graphics_catalog(data)
    def test_deflate(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "test.dat"
            compressor = zlib.compressobj(wbits=-15)
            raw = compressor.compress(fixture()) + compressor.flush()
            path.write_bytes(raw)
            self.assertEqual(read_dat(path)[1], fixture())
            path.write_bytes(raw[:-1])
            with self.assertRaises(ValueError):
                read_dat(path)
            path.write_bytes(raw + b"extra")
            with self.assertRaises(ValueError):
                read_dat(path)
if __name__ == "__main__":
    unittest.main()
