#ifndef ADXL345_H
#define ADXL345_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void setup_spi(void);   /* SSP1 as SPI master, mode 3, 1.92 MHz */
bool adxl_init(void);   /* checks the device ID and starts measuring */
void adxl_read_xyz(int16_t *x, int16_t *y, int16_t *z);
void adxl_write(uint8_t reg_addr, uint8_t data);
uint8_t adxl_read(uint8_t reg_addr);

#ifdef __cplusplus
}
#endif

#endif /* ADXL345_H */
