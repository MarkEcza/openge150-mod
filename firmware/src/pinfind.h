#pragma once
#include <stdint.h>
void pinfind_init(void);            /* only in the test build (-DPINFIND=1): see pinfind.c */
uint32_t pinfind_free(void);        /* bit n = pin n + 1 of pinfind_proto.h is free */
