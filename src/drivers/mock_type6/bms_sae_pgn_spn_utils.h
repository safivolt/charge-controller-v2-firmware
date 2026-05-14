#ifndef INC_BMS_SAE_PGN_SPN_UTILS_H_
#define INC_BMS_SAE_PGN_SPN_UTILS_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    ENDIANNESS_LSB,
    ENDIANNESS_MSB
} endianness_t;

uint32_t get_uint32_lsb(uint8_t *data);
uint32_t get_uint16_lsb(uint8_t *data);

#ifdef __cplusplus
}
#endif

#endif