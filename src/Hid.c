/********************************** (C) COPYRIGHT *******************************
 * File Name          : Hid.c
 * Description        : HID 报表构建实现（6KRO / NKRO / Win-Mac 重映射）
 *******************************************************************************/

#include "Hid.h"
#include "Keycodes.h"

/* 修饰键码范围：HID Usage 0xE0–0xE7（左/右 Ctrl、Shift、Alt、GUI） */
#define HID_MOD_MIN     0xE0
#define HID_MOD_MAX     0xE7
/* 普通键码范围：HID Usage 0x04–0x63 */
#define HID_KEY_MIN     0x04
#define HID_KEY_MAX     0x63

/* Win/Mac 修饰键交换：只交换 GUI <-> Alt 的左右两侧 */
uint16_t Hid_ApplyOSRemap(uint16_t kc, uint8_t os_mac)
{
    if (!os_mac)
    {
        return kc;
    }
    switch (kc)
    {
        case KC_LGUI: return KC_LALT;   /* 物理 Win  -> mac Option */
        case KC_LALT: return KC_LGUI;   /* 物理 Alt  -> mac Cmd    */
        case KC_RGUI: return KC_RALT;
        case KC_RALT: return KC_RGUI;
        default:      return kc;
    }
}

void Hid_Build6KRO(const uint16_t *keys, uint8_t n, uint8_t os_mac, uint8_t *report)
{
    uint8_t i;
    uint8_t mods = 0;
    uint8_t cnt  = 0;

    if (report == 0)
    {
        return;
    }

    /* 清零 8 字节 */
    for (i = 0; i < 8; i++)
    {
        report[i] = 0;
    }

    for (i = 0; i < n; i++)
    {
        uint16_t kc = keys[i];

        /* 修饰键组合（LSFT）：先置左 Shift 修饰位，再取低 8 位基础键继续解析 */
        if (KC_IS_LSFT(kc))
        {
            mods |= (uint8_t)(1u << (KC_LSFT - HID_MOD_MIN));
            kc &= 0x00FF;
        }

        kc = Hid_ApplyOSRemap(kc, os_mac);

        if (kc >= HID_MOD_MIN && kc <= HID_MOD_MAX)
        {
            /* 修饰键 -> report[0] 位图 */
            mods |= (uint8_t)(1u << (kc - HID_MOD_MIN));
        }
        else if (kc >= HID_KEY_MIN && kc <= HID_KEY_MAX)
        {
            /* 普通键 -> report[2..7]，最多 6 个 */
            if (cnt < HID_6KRO_MAX_KEYS)
            {
                report[2 + cnt] = (uint8_t)kc;
                cnt++;
            }
        }
        /* 其余键码（消费/层/自定义）理论上已被上游过滤，忽略 */
    }

    report[0] = mods;
    report[1] = 0;  /* reserved */
}

void Hid_BuildNKRO(const uint16_t *keys, uint8_t n, uint8_t os_mac, uint8_t *report)
{
    uint8_t i;

    if (report == 0)
    {
        return;
    }

    /* 清零 14 字节 */
    for (i = 0; i < 14; i++)
    {
        report[i] = 0;
    }

    for (i = 0; i < n; i++)
    {
        uint16_t kc = keys[i];

        /* 修饰键组合（LSFT）：置左 Shift 修饰位，取低 8 位基础键继续解析 */
        if (KC_IS_LSFT(kc))
        {
            report[0] |= (uint8_t)(1u << (KC_LSFT - HID_MOD_MIN));
            kc &= 0x00FF;
        }

        kc = Hid_ApplyOSRemap(kc, os_mac);

        if (kc >= HID_MOD_MIN && kc <= HID_MOD_MAX)
        {
            report[0] |= (uint8_t)(1u << (kc - HID_MOD_MIN));
        }
        else if (kc >= HID_KEY_MIN && kc <= 0x67)
        {
            /* 键位图：bit index = kc - 0x04，放在 report[1 + idx/8] */
            uint8_t idx = (uint8_t)(kc - HID_KEY_MIN);
            report[1 + (idx >> 3)] |= (uint8_t)(1u << (idx & 0x07));
        }
    }
}
