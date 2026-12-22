"""Checks the packet reader and the cone's direction. Needs no board or window."""

import math
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "viewer"))

import pyqtgraph.opengl as gl

from accelerometer_viewer import PacketReader, tilt_cone


def packet(x, y, z):
    return b"S" + struct.pack("<hhh", x, y, z) + b"\n"


class PacketReaderTest(unittest.TestCase):
    def test_samples_that_contain_the_marker_bytes(self):
        samples = [(10, 0x0A53, 256), (0x5353, -246, 10), (0x0A0A, 0x530A, 83)]
        data = b"".join(packet(*s) for s in samples)
        self.assertEqual(PacketReader().feed(data), samples)

    def test_packets_split_across_reads(self):
        reader = PacketReader()
        samples = [(i, -i, 256) for i in range(300)]
        data = b"".join(packet(*s) for s in samples)
        received = []
        for i in range(0, len(data), 3):
            received += reader.feed(data[i:i + 3])
        self.assertEqual(received, samples)

    def test_starting_in_the_middle_of_a_packet(self):
        data = packet(1, 2, 3)[5:] + packet(4, 5, 6)
        self.assertEqual(PacketReader().feed(data), [(4, 5, 6)])


class TiltTest(unittest.TestCase):
    def test_cone_matches_every_tilt(self):
        """Turning the sensor's 'up' reading with the cone must point it straight up."""
        cone = gl.GLMeshItem(meshdata=None)
        for tilt in range(0, 180, 15):
            for heading in range(0, 360, 15):
                t, h = math.radians(tilt), math.radians(heading)
                x = 256 * math.sin(t) * math.cos(h)
                y = 256 * math.sin(t) * math.sin(h)
                z = 256 * math.cos(t)
                tilt_cone(cone, x, y, z)
                m = cone.transform().matrix()[:3, :3] / 2
                up = m @ [x / 256, y / 256, z / 256]
                for got, want in zip(up, (0, 0, 1)):
                    self.assertAlmostEqual(got, want, places=4)


if __name__ == "__main__":
    unittest.main()
