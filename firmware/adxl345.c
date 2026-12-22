#include "adxl345.h"

/*
 * ===================================================================
 * LPC1768 Peripheral Register Definitions
 * ===================================================================
 */

// --- System Control ---
#define PCONP      *((volatile uint32_t*) 0x400FC0C4) // Power Control for Peripherals
#define PCLKSEL0   *((volatile uint32_t*) 0x400FC1A8) // Peripheral Clock Selection 0

// --- Pin Control ---
#define PINSEL0    *((volatile uint32_t*) 0x4002C000) // PINSEL0 for P0.0 to P0.15

// --- GPIO (for Manual Chip Select) ---
// We will use P0.6 as our manual Chip Select (CS/SSEL)
#define FIODIR0    *((volatile uint32_t*) 0x2009C000) // GPIO Port 0 Direction
#define FIOSET0    *((volatile uint32_t*) 0x2009C018) // GPIO Port 0 Set
#define FIOCLR0    *((volatile uint32_t*) 0x2009C01C) // GPIO Port 0 Clear
#define CS_PIN     (1U << 6) // Chip Select is on P0.6

// --- SSP1 (SPI) Registers ---
#define SSP1CR0    *((volatile uint32_t*) 0x40030000) // Control Register 0
#define SSP1CR1    *((volatile uint32_t*) 0x40030004) // Control Register 1
#define SSP1DR     *((volatile uint32_t*) 0x40030008) // Data Register
#define SSP1SR     *((volatile uint32_t*) 0x4003000C) // Status Register
#define SSP1CPSR   *((volatile uint32_t*) 0x40030010) // Clock Prescaler Register

/*
 * ===================================================================
 * Configuration Constants
 * ===================================================================
 */

// --- PCONP ---
#define PCSSP1     (1U << 10) // SSP1 interface power/clock control

// --- PCLKSEL0 ---
#define PCLK_SSP1  (0b01 << 20) // PCLK = CCLK (96 MHz under Mbed OS)

// --- PINSEL0 ---
// P0.6 = GPIO (for CS)
#define SCK1       (0b10U << 14) // P0.7 as SCK1
#define MISO1      (0b10U << 16) // P0.8 as MISO1
#define MOSI1      (0b10U << 18) // P0.9 as MOSI1

// --- SSP1CR0 ---
#define DSS_8_BIT  (0b0111U << 0) // 8-bit data (for ADXL345)
#define FRF_MASK   (0b11U << 4)   // Mask for Frame Format (set to 00 for SPI)
#define CPOL       (1U << 6)      // Clock Polarity (1 = Idle High)
#define CPHA       (1U << 7)      // Clock Phase (1 = Capture on 2nd edge)
#define SCR        (0U << 8)      // Serial Clock Rate

// --- SSP1CR1 ---
#define SSE        (1U << 1)      // SSP Enable
#define MS         (1U << 2)      // Master/Slave Mode (0 = Master)

// --- SSP1CPSR ---
// BitRate = PCLK / (CPSDVSR * (SCR + 1))
// 1.92 MHz = 96 MHz / (50 * (0 + 1))
#define CPSDVSR    (50U) //  Must be an even value, 2-254

// --- SSP1SR (Status Flags) ---
#define TNF        (1U << 1) // Transmit FIFO Not Full
#define RNE        (1U << 2) // Receive FIFO Not Empty
#define BSY        (1U << 4) // Busy

/*
 * ===================================================================
 * ADXL345 Definitions
 * ===================================================================
 */
#define ADXL_DEVID_REG      (0x00) // Device ID Register
#define ADXL_POWER_CTL_REG  (0x2D) // Power-saving features control
#define ADXL_MEASURE_BIT    (0x08) // Puts device in measurement mode
#define ADXL_READ_BIT       (0x80) // Bit 7 set to 1 for read operations
#define ADXL_MULTI_BIT      (0x40) // Bit 6 set to 1 to read several registers in a row
#define ADXL_DATAX0         (0x32) // First of six data registers: X, Y, Z, low byte first
#define ADXL_DEVICE_ID      (0xE5)

/*
 * ===================================================================
 * Core Functions
 * ===================================================================
 */

/**
 * @brief Configures and enables the SSP1 peripheral for SPI Master Mode.
 * - 8-bit data
 * - SPI Mode 3 (CPOL=1, CPHA=1)
 * - 1.92 MHz clock (96 MHz PCLK / 50)
 * - P0.6 used as manual GPIO for Chip Select
 */
void setup_spi(void) {
    // 1. Power on SSP1 and set peripheral clock
    PCONP |= PCSSP1;
    PCLKSEL0 &= ~(0b11U << 20);
    PCLKSEL0 |= PCLK_SSP1; // Set PCLK_SSP1 = CCLK

    // 2. Configure pins: SCK1, MISO1, MOSI1
    //    We do NOT use hardware SSEL1 (P0.6). We use it as GPIO.
    PINSEL0 |= (SCK1 | MISO1 | MOSI1);

    // 3. Configure P0.6 as GPIO Output for manual Chip Select
    PINSEL0 &= ~(0b11U << 12); // Ensure P0.6 is GPIO
    FIODIR0 |= CS_PIN;        // Set P0.6 as output
    FIOSET0 = CS_PIN;         // Set CS pin high (deselected)

    // 4. Configure SSP1CR0: 8-bit, SPI mode, CPOL=1, CPHA=1
    //    We set SCR=0
    SSP1CR0 = (DSS_8_BIT | CPOL | CPHA | SCR);
    SSP1CR0 &= ~FRF_MASK; // Clear FRF bits to 00 for SPI

    // 5. Set SPI clock speed
    //    Use direct assignment, not |=
    SSP1CPSR = CPSDVSR; // 96 MHz / 50 = 1.92 MHz

    // 6. Enable SSP1 in Master Mode
    SSP1CR1 &= ~MS; // Clear MS bit (Master Mode)
    SSP1CR1 |= SSE; // Set SSE bit (Enable SSP)
}

/**
 * @brief Sends one byte and receives one byte via SPI.
 * @param data_out The 8-bit data to send.
 * @return The 8-bit data received.
 */

uint8_t spi_transfer(uint8_t data_out) {

    // 1. Wait until Transmit FIFO is Not Full (TNF=1)
    while (!(SSP1SR & TNF));

    // 2. Write data to the data register
    SSP1DR = data_out;

    // 3. Wait until Receive FIFO is Not Empty (RNE=1)
    while (!(SSP1SR & RNE));

    // 4. Read data (this also clears the RNE flag)
    return (SSP1DR & 0xFF);
}
/**
 * @brief Asserts the chip select line (pulls P0.6 LOW).
 */
static inline void chip_select_low(void) {
    FIOCLR0 = CS_PIN;
}

/**
 * @brief De-asserts the chip select line (pulls P0.6 HIGH).
 */
static inline void chip_select_high(void) {
    FIOSET0 = CS_PIN;
}

/*
 * ===================================================================
 * ADXL345 Driver Functions
 * ===================================================================
 */

/**
 * @brief Writes a single byte to an ADXL345 register.
 * @param reg_addr The 8-bit register address.
 * @param data The 8-bit data to write.
 */
void adxl_write(uint8_t reg_addr, uint8_t data) {
    chip_select_low();

    spi_transfer(reg_addr); // Send address (Write bit 7 is 0)
    spi_transfer(data);     // Send data

    chip_select_high();
}

/**
 * @brief Reads a single byte from an ADXL345 register.
 * @param reg_addr The 8-bit register address.
 * @return The 8-bit data read from the register.
 */

uint8_t adxl_read(uint8_t reg_addr) {
    uint8_t data;

    // Set the Read bit (bit 7)
    reg_addr |= ADXL_READ_BIT;

    chip_select_low();

    spi_transfer(reg_addr);     // Send address with Read bit
    data = spi_transfer(0x00);  // Send dummy byte to clock in data you asked for

    chip_select_high();

    return data;
}

/**
 * @brief Checks that the sensor answers and starts measuring.
 * @return false if the device ID is wrong, for example because of a loose wire.
 */
bool adxl_init(void) {
    if (adxl_read(ADXL_DEVID_REG) != ADXL_DEVICE_ID) {
        return false;
    }
    adxl_write(ADXL_POWER_CTL_REG, ADXL_MEASURE_BIT);
    return true;
}

/**
 * @brief Reads all three axes in one transfer, so they belong to the same sample.
 */
void adxl_read_xyz(int16_t *x, int16_t *y, int16_t *z) {
    uint8_t d[6];

    chip_select_low();

    spi_transfer(ADXL_DATAX0 | ADXL_READ_BIT | ADXL_MULTI_BIT);
    for (int i = 0; i < 6; i++) {
        d[i] = spi_transfer(0x00);
    }

    chip_select_high();

    *x = (int16_t)((d[1] << 8) | d[0]);
    *y = (int16_t)((d[3] << 8) | d[2]);
    *z = (int16_t)((d[5] << 8) | d[4]);
}
