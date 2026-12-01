#ifndef MW_SIN_H
#define MW_SIN_H

#include <stdint.h>

/* phase in [0..1023] representing [0..2*pi), returns [-1024..1024] */
int16_t mw_sin1024(uint32_t phase);
int16_t mw_cos1024(uint32_t phase);

#endif
