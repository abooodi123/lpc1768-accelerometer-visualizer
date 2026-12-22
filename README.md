# LPC1768 Accelerometer Visualizer

A live 3D view of an ADXL345 accelerometer. Tilt the sensor and a cone on the screen tilts with it, next to the reading of each axis in g.

![The cone following a moving tilt](docs/viewer.gif)

*The viewer running on simulated readings.*

## How it works

```
ADXL345  --SPI-->  LPC1768  --USB serial-->  Python viewer
```

- **Sensor driver** ([`firmware/adxl345.c`](firmware/adxl345.c)) sets up the SSP1 peripheral and talks to the ADXL345 directly through the LPC1768 registers, in SPI mode 3 at 1.92 MHz. All three axes are read in one transfer, so they belong to the same sample.
- **Firmware** ([`firmware/main.cpp`](firmware/main.cpp)) runs on Mbed OS. It checks the sensor's device ID at startup, then sends about 100 samples a second.
- **Viewer** ([`viewer/`](viewer)) draws with PyQt5 and pyqtgraph. It refreshes every 20 ms and always shows the newest sample.

### From acceleration to tilt

When the sensor is still, the only acceleration it measures comes from gravity, so the three readings show which way is up:

```
roll  = atan2(y, z)
pitch = atan2(-x, sqrt(y² + z²))
```

The cone is turned by the roll first and then by the pitch.

Gravity says nothing about rotation around the vertical axis, so turning the sensor flat on a table does not move the cone. Shaking it adds acceleration that looks like tilt.

### Serial protocol

Each sample is an 8-byte packet at 921600 baud:

| Byte | 0 | 1-2 | 3-4 | 5-6 | 7 |
|---|---|---|---|---|---|
| Content | `'S'` | X | Y | Z | `'\n'` |

The axes are little-endian signed 16-bit values, 256 per g. A reading can contain the same bytes as the markers, so the viewer finds packets by their length and both markers instead of splitting the data into lines.

## Wiring

| ADXL345 | mbed pin | LPC1768 pin |
|---|---|---|
| CS | p8 | P0.6 |
| SCL (clock) | p7 | P0.7 |
| SDO (data out) | p6 | P0.8 |
| SDA (data in) | p5 | P0.9 |
| VCC | 3.3 V | |
| GND | GND | |

LED1 lights up if the sensor does not answer.

## Build and run

1. Create an Mbed OS 6 project for the LPC1768 and add the files in `firmware/`. They build with Mbed OS 6.17.
2. Copy the `.bin` file to the board's USB drive and press reset.
3. Start the viewer with the board's serial port:

```sh
pip install -r viewer/requirements.txt
python viewer/accelerometer_viewer.py COM19
```

To test the packet reader and the tilt calculation without a board:

```sh
python tests/test_viewer.py
```
