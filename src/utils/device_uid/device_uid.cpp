#include <device_uid.h>

uint64_t get_device_uid(){

    uint8_t uid[8];

    if(hwinfo_get_device_eui64(uid) != 0){
        return 0;
    }

    uint64_t value = 0;

    for (int i = 0; i < 8; i++) {
        value |= ((uint64_t)uid[i]) << (8 * (7 - i));
    }

    return value;
}
