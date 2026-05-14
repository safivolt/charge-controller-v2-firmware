#ifndef INC_SLCAN_UTILS_H_
#define INC_SLCAN_UTILS_H_

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stddef.h>
#include <ctype.h>
#include "can_utils.h"
// #include "hex_utils.h"

#define SLCAN_MAX_FRAME_LEN 32

#ifdef __cplusplus
extern "C" {
#endif

int can_msg_to_slcan(const can_msg_t *msg, char *out, uint32_t out_size);
int slcan_to_can_msg(const char *frame, can_msg_t *msg);

#ifdef __cplusplus
}
#endif

#endif /* INC_SLCAN_UTILS_H_ */