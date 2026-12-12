/********************************** (C) COPYRIGHT *******************************
 * File Name          : Consumer.c
 * Description        : 消费类控制通道实现
 *******************************************************************************/

#include "Consumer.h"
#include "Keycodes.h"

uint16_t Consumer_KeycodeToUsage(uint16_t kc)
{
    switch (kc)
    {
        case KC_MUTE:         return CONSUMER_USAGE_MUTE;
        case KC_VOLU:         return CONSUMER_USAGE_VOL_UP;
        case KC_VOLD:         return CONSUMER_USAGE_VOL_DN;
        case KC_MNXT:         return CONSUMER_USAGE_NEXT;
        case KC_MPRV:         return CONSUMER_USAGE_PREV;
        case KC_MSTP:         return CONSUMER_USAGE_STOP;
        case KC_MPLY:         return CONSUMER_USAGE_PLAY;
        case KC_EJCT:         return CONSUMER_USAGE_EJECT;
        default:              return 0;
    }
}

void Consumer_BuildReport(uint16_t usage, uint8_t *report)
{
    if (report == 0)
    {
        return;
    }
    /* HID 消费类报表为小端 16bit usage；0 表示无按键 */
    report[0] = (uint8_t)(usage & 0xFF);
    report[1] = (uint8_t)((usage >> 8) & 0xFF);
}
