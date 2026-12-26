#ifndef _CHARGE_CONTROLLER_DEVICE_UID_H
#define _CHARGE_CONTROLLER_DEVICE_UID_H

#include <zephyr/drivers/hwinfo.h>
#include <inttypes.h>

uint64_t cc_get_device_uid();

#endif //_CHARGE_CONTROLLER_DEVICE_UID_H