#include <device_uid.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(util_device_uid, LOG_LEVEL_DBG);

/* The STM32 unique ID is 96 bits long. No part of it is unique on its own: chips of
 * the same batch share most of it */
#define DEVICE_UID_HW_ID_LEN 12

/* 64-bit FNV-1a hash */
#define FNV1A_64_OFFSET_BASIS 0xcbf29ce484222325ULL
#define FNV1A_64_PRIME        0x100000001b3ULL

/* IDs run from 1 to this number */
#define DEVICE_UID_MAX 256

uint64_t cc_get_device_uid(){

    uint8_t hw_id[DEVICE_UID_HW_ID_LEN];

    if(hwinfo_get_device_id(hw_id, sizeof(hw_id)) != (ssize_t)sizeof(hw_id)){
        return 0;
    }

    /* Hash the whole ID, so that every byte of it counts. The hub addresses the charger by
     * the result: changing how it is made changes the ID of every charger */
    uint64_t hash = FNV1A_64_OFFSET_BASIS;

    for(uint8_t byte : hw_id){
        hash ^= byte;
        hash *= FNV1A_64_PRIME;
    }

    /* Mix the high half in: the low bits of the hash alone are its weakest */
    hash ^= hash >> 32;

    return (hash % DEVICE_UID_MAX) + 1;
}
