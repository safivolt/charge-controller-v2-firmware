#include "bms_sae_pgn_spn_utils.h"

uint32_t get_uint32_lsb(uint8_t *data)
{
    return (uint32_t)(data[3] << 24 | data[2] << 16 | data[1] << 8 | data[0]);
}

uint32_t get_uint16_lsb(uint8_t *data)
{
    return (uint32_t)(data[1] << 8 | data[0]);
}