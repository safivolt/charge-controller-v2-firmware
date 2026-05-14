#ifndef INC_BMS_SAE_PGN_SPN_DEF_H_
#define INC_BMS_SAE_PGN_SPN_DEF_H_

#define BMS_SAE_ADDRESS               0XF4
#define PGN_BATTERY_MAX_MV            0XFF00
#define PGN_BATTERY_MAX_MA            0XFF01
#define PGN_BATTERY_MAX_MW            0XFF02
#define PGN_BATTERY_MAX_DEGC          0XFF03
#define PGN_BATTERY_MV                0XFF04
#define PGN_BATTERY_MA                0XFF05
#define PGN_BATTERY_SOC               0XFF06
#define PGN_BATTERY_SOH               0XFF07
#define PGN_BATTERY_TEMP_MAX          0XFF08
#define PGN_BATTERY_TEMP_MIN          0XFF09
#define PGN_BATTERY_PROTECTION_FLAGS  0XFF0A
#define PGN_BATTERY_FAULT_FLAGS       0XFF0B
#define PGN_BATTERY_WARNING_FLAGS     0XFF0C
#define PGN_BATTERY_SERIAL            0XFF0D
#define PGN_BATTERY_VENDOR            0XFF0E

#define PGN_BATTERY_LIMITS            0xFF10
#define PGN_BATTERY_STATUS            0xFF11
#define PGN_BATTERY_FLAGS             0xFF12
#define PGN_BATTERY_IDENTITY          0xFF13

#endif /* INC_BMS_SAE_PGN_SPN_DEF_H_ */