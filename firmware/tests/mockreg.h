/* Replaces src/rt1052.h in PC tests: the same names, but every register access goes through mock_reg() of the test. */
#pragma once
#include <stdint.h>
extern void *mock_reg(uint32_t a);
#define REG32(a) (*(volatile uint32_t *)mock_reg((uint32_t)(a)))
#define REG16(a) (*(volatile uint16_t *)mock_reg((uint32_t)(a)))
#define REG8(a)  (*(volatile uint8_t *)mock_reg((uint32_t)(a)))
