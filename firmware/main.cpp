/* Reads an ADXL345 about 100 times a second and sends each sample over USB serial.
 *
 * Packet, 8 bytes: 'S', X, Y, Z as little-endian int16, '\n'
 */

#include "mbed.h"

#include "adxl345.h"

int main() {
    DigitalOut sensor_error(LED1, 0);
    BufferedSerial pc(USBTX, USBRX, 921600);

    setup_spi();
    if (!adxl_init()) {
        sensor_error = 1;   // the sensor does not answer: check the wiring
        while (true) {
            ThisThread::sleep_for(1s);
        }
    }

    while (true) {
        int16_t x, y, z;
        adxl_read_xyz(&x, &y, &z);

        uint8_t packet[8];
        packet[0] = 'S';
        memcpy(&packet[1], &x, 2);
        memcpy(&packet[3], &y, 2);
        memcpy(&packet[5], &z, 2);
        packet[7] = '\n';
        pc.write(packet, sizeof packet);

        ThisThread::sleep_for(10ms);
    }
}
