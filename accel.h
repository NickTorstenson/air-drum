#ifndef ACCEL_H
#define ACCEL_H

#include <stdint.h>

void    Accel_Init(void);
uint8_t Accel_ReadReg(uint8_t reg);
void    Accel_ReadXYZ(int16_t *x, int16_t *y, int16_t *z);

#endif