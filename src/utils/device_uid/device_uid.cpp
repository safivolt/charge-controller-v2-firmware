#include <device_uid.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(util_device_uid, LOG_LEVEL_DBG);

uint64_t cc_get_device_uid(){

    uint8_t uid[8];

    if(hwinfo_get_device_id(uid, 8) < 0){
        return 0;
    }

    uint64_t value = 0x00;

    for (int i = 0; i < 8; i++) {
        value |= ((uint64_t)uid[i]); // Use only the 8 LSBs of the device ID (value |= ((uint64_t)uid[i]) << (8 * (7 - i));)

    }

    value  = 0xC0FFEE;

    return value;
}
