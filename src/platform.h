#ifndef PLATFORM_H
#define PLATFORM_H
#include <stdint.h>
#define REG8(a) (*(volatile uint8_t *)(a))
#define REG16(a) (*(volatile uint16_t *)(a))
#define REG32(a) (*(volatile uint32_t *)(a))
#define GP0 REG32(0xbf801810)
#define GP1 REG32(0xbf801814)
void platform_init(void);
#endif
