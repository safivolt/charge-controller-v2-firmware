#include "slcan_utils.h"
// #include <string.h>
// #include <stdio.h>
// #include <stddef.h>
// #include <ctype.h>

/*
 * SLCAN frame types:
 *
 * Standard Data  : tIII#DATA
 * Standard Remote: rIII#LEN
 * Extended Data  : TIIIIIIII#DATA
 * Extended Remote: RIIIIIIII#LEN
 *
 * Example:
 * t1234DEADBEEF
 * T18FF50E5081122334455667788
 */

static int hex_char_to_val(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';

    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;

    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;

    return -1;
}

static int hex_byte_to_u8(const char *s, uint8_t *val)
{
    int hi = hex_char_to_val(s[0]);
    int lo = hex_char_to_val(s[1]);

    if (hi < 0 || lo < 0)
        return -1;

    *val = (uint8_t)((hi << 4) | lo);
    return 0;
}

uint32_t get_uval_from_nibbles(char *s, uint8_t count)
{
    uint32_t ret = 0;

    for (uint8_t i=0; i<count; i++)
    {
        ret <<= 4;
        ret |= hex_char_to_val(s[i]);
    }

    return ret;
}

/**
 * Encode CAN message to SLCAN frame.
 *
 * @param msg       CAN message input
 * @param out       Output string buffer
 * @param out_size  Output buffer size
 *
 * @return 0 on success
 *        -1 on invalid parameters
 *        -2 on insufficient buffer size
 */
int can_msg_to_slcan(const can_msg_t *msg, char *out, uint32_t out_size)
{
    if (!msg || !out)
        return -1;

    if (msg->dlc > 8)
        return -1;

    uint32_t required = 0;

    if (msg->id.ide == CAN_ID_EXT_ENUM)
        required = 1 + 8 + 1 + (msg->remote ? 0 : msg->dlc * 2) + 1;
    else
        required = 1 + 3 + 1 + (msg->remote ? 0 : msg->dlc * 2) + 1;

    if (out_size < required)
        return -2;

    char *p = out;

    /* Frame type */
    if (msg->id.ide == CAN_ID_EXT_ENUM)
    {
        *p++ = (msg->remote == CAN_RTR_REMOTE_ENUM) ? 'R' : 'T';

        sprintf(p, "%08X", msg->id.val);
        p += 8;
    }
    else
    {
        *p++ = (msg->remote == CAN_RTR_REMOTE_ENUM) ? 'r' : 't';

        sprintf(p, "%03X", msg->id.val & 0x7FF);
        p += 3;
    }

    /* DLC */
    *p++ = (char)('0' + msg->dlc);

    /* Data */
    if (msg->remote == CAN_RTR_DATA_ENUM)
    {
        for (uint32_t i = 0; i < msg->dlc; i++)
        {
            sprintf(p, "%02X", msg->data[i]);
            p += 2;
        }
    }
    *p++ = '\r';
    *p = '\0';

    return 0;
}

/**
 * Decode SLCAN frame to CAN message.
 *
 * @param frame Input SLCAN string
 * @param msg   Output CAN message
 *
 * @return 0 on success
 *        -1 on invalid parameters
 *        -2 on malformed frame
 */
int slcan_to_can_msg(const char *frame, can_msg_t *msg)
{
    if (!frame || !msg)
        return -1;

    memset(msg, 0, sizeof(can_msg_t));

    char type = frame[0];

    switch (type)
    {
        case 't':
            msg->id.ide = CAN_ID_STD_ENUM;
            msg->remote = CAN_RTR_DATA_ENUM;
            break;

        case 'r':
            msg->id.ide = CAN_ID_STD_ENUM;
            msg->remote = CAN_RTR_REMOTE_ENUM;
            break;

        case 'T':
            msg->id.ide = CAN_ID_EXT_ENUM;
            msg->remote = CAN_RTR_DATA_ENUM;
            break;

        case 'R':
            msg->id.ide = CAN_ID_EXT_ENUM;
            msg->remote = CAN_RTR_REMOTE_ENUM;
            break;

        default:
            return -2;
    }

    const char *p = &frame[1];

    /* Parse ID */
    if (msg->id.ide == CAN_ID_EXT_ENUM)
    {
        char id_str[9] = {0};

        memcpy(id_str, p, 8);
        msg->id.val = get_uval_from_nibbles(id_str, 8);

        p += 8;
    }
    else
    {
        char id_str[4] = {0};

        memcpy(id_str, p, 3);
        msg->id.val = get_uval_from_nibbles(id_str, 3);

        p += 3;
    }

    /* Parse DLC */
    if (!isdigit((unsigned char)*p))
        return -2;

    msg->dlc = (uint32_t)(*p - '0');
    p++;

    if (msg->dlc > 8)
        return -2;

    /* Parse data bytes */
    if (msg->remote == CAN_RTR_DATA_ENUM)
    {
        for (uint32_t i = 0; i < msg->dlc; i++)
        {
            if (hex_byte_to_u8(p, &msg->data[i]) != 0)
                return -2;

            p += 2;
        }
    }

    return 0;
}