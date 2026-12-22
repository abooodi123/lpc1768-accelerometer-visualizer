"""Live 3D view of an ADXL345 accelerometer: a cone that tilts with the board.

Usage: python accelerometer_viewer.py COM19
"""

import argparse
import math
import struct
import sys

import numpy as np
import pyqtgraph.opengl as gl
import serial
from PyQt5 import QtCore, QtWidgets

BAUD_RATE = 921600
UPDATE_MS = 20
COUNTS_PER_G = 256      # ADXL345 at its default range of +/-2 g


class PacketReader:
    """Finds packets in the byte stream: 'S', three little-endian int16, '\\n'.

    A sample can contain the bytes 'S' or '\\n' itself, so packets are found by
    their fixed length and both markers, not by splitting the stream into lines.
    """

    SIZE = 8

    def __init__(self):
        self._buffer = bytearray()

    def feed(self, data):
        """Add received bytes and return the complete samples as (x, y, z)."""
        self._buffer += data
        samples = []
        i = 0
        while i + self.SIZE <= len(self._buffer):
            if self._buffer[i] == ord("S") and self._buffer[i + 7] == ord("\n"):
                samples.append(struct.unpack_from("<hhh", self._buffer, i + 1))
                i += self.SIZE
            else:
                i += 1
        del self._buffer[:i]
        return samples


def accel_to_angles(ax, ay, az):
    """Pitch and roll in degrees, from the direction of gravity."""
    pitch = math.atan2(-ax, math.sqrt(ay * ay + az * az))
    roll = math.atan2(ay, az)
    return math.degrees(pitch), math.degrees(roll)


def tilt_cone(cone, x, y, z):
    """Turn the cone to match one sample."""
    pitch, roll = accel_to_angles(x, y, z)
    cone.resetTransform()
    cone.scale(2, 2, 2)
    cone.rotate(roll, 1, 0, 0)     # roll has to come first
    cone.rotate(pitch, 0, 1, 0)


def make_cone_mesh(radius=1.0, height=2.5, segments=32):
    """Cone centered on the origin with its tip on the Z axis."""
    base = [
        [radius * math.cos(a), radius * math.sin(a), -height / 2]
        for a in (2 * math.pi * i / segments for i in range(segments))
    ]
    verts = [[0, 0, height / 2]] + base + [[0, 0, -height / 2]]
    center = len(verts) - 1

    faces = []
    for i in range(segments):
        a, b = i + 1, (i + 1) % segments + 1
        faces.append([0, a, b])
        faces.append([center, b, a])

    return gl.MeshData(vertexes=np.array(verts, float), faces=np.array(faces, int))


class Viewer(QtWidgets.QWidget):
    def __init__(self, port):
        super().__init__()
        self.port = port
        self.reader = PacketReader()

        self.setWindowTitle("ADXL345 3D viewer")
        self.resize(800, 700)

        view = gl.GLViewWidget()
        view.setCameraPosition(distance=14, azimuth=135)
        grid = gl.GLGridItem()
        grid.translate(0, 0, -3)
        view.addItem(grid)
        for end, color in (
            ((4, 0, 0), (1, 0, 0, 1)),
            ((0, 4, 0), (0, 1, 0, 1)),
            ((0, 0, 4), (0, 0, 1, 1)),
        ):
            view.addItem(
                gl.GLLinePlotItem(pos=np.array([(0, 0, 0), end], float), color=color, width=2)
            )

        self.cone = gl.GLMeshItem(
            meshdata=make_cone_mesh(),
            smooth=False,
            shader="shaded",
            color=(0.6, 0.9, 1, 1),
            drawEdges=True,
            edgeColor=(0.1, 0.2, 0.4, 1),
        )
        self.cone.scale(2, 2, 2)
        view.addItem(self.cone)

        self.label = QtWidgets.QLabel("Waiting for data")
        self.label.setStyleSheet("font-size: 16px; padding: 6px;")

        layout = QtWidgets.QVBoxLayout(self)
        layout.addWidget(view, 1)
        layout.addWidget(self.label)

        self.timer = QtCore.QTimer(self)
        self.timer.timeout.connect(self.update_view)
        self.timer.start(UPDATE_MS)

    def update_view(self):
        """Show the newest sample; older ones waiting in the buffer are skipped."""
        try:
            samples = self.reader.feed(self.port.read(self.port.in_waiting))
        except (serial.SerialException, OSError):
            self.timer.stop()
            self.label.setText("Connection lost")
            return
        if not samples:
            return

        x, y, z = samples[-1]
        tilt_cone(self.cone, x, y, z)
        self.label.setText(
            "    ".join(f"{n} = {v / COUNTS_PER_G:+.2f} g" for n, v in zip("XYZ", (x, y, z)))
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("port", help="serial port of the board, such as COM19 or /dev/ttyACM0")
    args = parser.parse_args()

    try:
        port = serial.Serial(args.port, BAUD_RATE, timeout=0)
    except serial.SerialException as error:
        sys.exit(f"Could not open {args.port}: {error}")

    app = QtWidgets.QApplication(sys.argv)
    window = Viewer(port)
    window.show()
    try:
        return app.exec_()
    finally:
        port.close()


if __name__ == "__main__":
    sys.exit(main())
