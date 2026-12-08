#include "stm32f4xx_hal.h"
#include "accel.h"
#include "micros.h"

#define ACCEL_CS_PORT   GPIOE
#define ACCEL_CS_PIN    GPIO_PIN_3

// Accel Registers
#define LIS3DSH_WHO_AM_I_ADDR    0x0F
#define LIS3DSH_WHO_AM_I_VAL 0x3FU // test if the correct device is being read
#define LIS3DSH_CTRL_REG3   0x23U
#define LIS3DSH_CTRL_REG4   0x20U
#define LIS3DSH_OUT_X_L     0x28U

#define ACCEL_CS_LOW() HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_RESET)
#define ACCEL_CS_HIGH() HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_SET)

extern SPI_HandleTypeDef hspi1;

void Accel_WriteReg(uint8_t reg, uint8_t val)
{
    uint8_t tx[2] = {(uint8_t)(reg & 0x7FU), val}; 
		uint8_t rx[2] = {0U, 0U}; // trying dummy rx
		
		ACCEL_CS_LOW();
		HAL_StatusTypeDef st = HAL_SPI_TransmitReceive(&hspi1, tx, rx, 2U, 100U); // changed to tx + rx for debug, st for state reading
		ACCEL_CS_HIGH();
		(void)st;
		
		// timing debug attempt
		for (volatile uint32_t i = 0; i < 100U; i++) {__NOP();}
}

uint8_t Accel_ReadReg(uint8_t reg)
{
    uint8_t tx[2] = {reg | 0x80U, 0x00U};
    uint8_t rx[2] = {0U};
    ACCEL_CS_LOW();
		HAL_StatusTypeDef st = HAL_SPI_TransmitReceive(&hspi1, tx, rx, 2U, 100U); // change from HAL_MAX_DELAY for debug
		ACCEL_CS_HIGH();
		for (volatile uint32_t i = 0; i < 100U; i++) {__NOP();}
		(void)st;
    return rx[1];
}

uint8_t Accel_Init(void)
{
		ACCEL_CS_HIGH();
		uint32_t t0 = Micros_Now();
		while (Micros_Since(t0) < 10000U) {}
			
		(void)Accel_ReadReg(LIS3DSH_WHO_AM_I_ADDR);
		uint8_t id = Accel_ReadReg(LIS3DSH_WHO_AM_I_ADDR);
		if (id != LIS3DSH_WHO_AM_I_VAL) {return 0U;}
		
		
    // 100 Hz X/Y/Z accel enabled, DDRY HIGH and INT2 (PE1)
    Accel_WriteReg(LIS3DSH_CTRL_REG4, 0x67U);
    Accel_WriteReg(LIS3DSH_CTRL_REG3, 0xA8U);
		
		return 1U;
}

void Accel_ReadXYZ(int16_t *x, int16_t *y, int16_t *z)
{
    uint8_t tx[7] = {LIS3DSH_OUT_X_L | 0x80U, 0, 0, 0, 0, 0, 0};
    uint8_t rx[7] = {0};
		
		ACCEL_CS_LOW();
    HAL_SPI_TransmitReceive(&hspi1, tx, rx, 7U, 10U);
		ACCEL_CS_HIGH();
		
    *x = (int16_t)((rx[2] << 8) | rx[1]);
    *y = (int16_t)((rx[4] << 8) | rx[3]);
    *z = (int16_t)((rx[6] << 8) | rx[5]);
}
