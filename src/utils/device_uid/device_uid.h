#ifndef _CHARGE_CONTROLLER_DEVICE_UID_H
#define _CHARGE_CONTROLLER_DEVICE_UID_H

#include <zephyr/drivers/hwinfo.h>
#include <inttypes.h>

/**
 * @brief Get the ID of this charger, made from the unique ID of its chip
 *
 * With so few IDs, two chargers can get the same one: check before installing them on
 * the same hub.
 *
 * @return uint64_t device ID from 1 to 256, the same on every boot; 0 if the chip ID
 *         cannot be read
 */
uint64_t cc_get_device_uid();

#endif //_CHARGE_CONTROLLER_DEVICE_UID_H