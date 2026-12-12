/********************************** (C) COPYRIGHT *******************************
 * File Name          : Keycodes.h
 * Description        : 4.2 键盘键码定义（QMK 风格 16bit 键码空间）
 *
 *   键码分四段，与 QMK/Vial 对齐，方便二期接入 Vial 改键：
 *     0x0000–0x00FF  基础 HID 键码（字母/数字/符号/修饰键/编辑键）+ 消费类键
 *     0x0100–0x1FFF  修饰键组合（LSFT(kc)：符号层 Shift+基础键）
 *     0x5200–0x52FF  层操作（MO/TG/TO/DF）
 *     0x7C00–0x7CFF  厂商自定义动作（OS 切换/通道切换/灯切换），不进 HID 报表
 *
 *   解析入口在 Keymap.c：Keymap_GetKeycode() 返回本文件定义的键码，
 *   Hid.c 再把它翻译成 HID 报表字节 / 消费类 usage。
 *******************************************************************************/

#ifndef __KEYCODES_H
#define __KEYCODES_H

/* ------------------------------------------------------------------ *
 *  基础键码（HID Usage Page 0x07，Keyboard/Keypad）
 * ------------------------------------------------------------------ */
#define KC_NO           0x0000  /* 无键：吞掉，不上报                         */
#define KC_TRNS         0x0001  /* 透明：穿透到下一层                         */

/* 字母 */
#define KC_A            0x0004
#define KC_B            0x0005
#define KC_C            0x0006
#define KC_D            0x0007
#define KC_E            0x0008
#define KC_F            0x0009
#define KC_G            0x000A
#define KC_H            0x000B
#define KC_I            0x000C
#define KC_J            0x000D
#define KC_K            0x000E
#define KC_L            0x000F
#define KC_M            0x0010
#define KC_N            0x0011
#define KC_O            0x0012
#define KC_P            0x0013
#define KC_Q            0x0014
#define KC_R            0x0015
#define KC_S            0x0016
#define KC_T            0x0017
#define KC_U            0x0018
#define KC_V            0x0019
#define KC_W            0x001A
#define KC_X            0x001B
#define KC_Y            0x001C
#define KC_Z            0x001D

/* 数字行（主键盘） */
#define KC_1            0x001E
#define KC_2            0x001F
#define KC_3            0x0020
#define KC_4            0x0021
#define KC_5            0x0022
#define KC_6            0x0023
#define KC_7            0x0024
#define KC_8            0x0025
#define KC_9            0x0026
#define KC_0            0x0027

/* 主键盘功能/符号 */
#define KC_ENT          0x0028  /* Enter                                      */
#define KC_ESC          0x0029  /* Escape                                     */
#define KC_BSPC         0x002A  /* Backspace                                  */
#define KC_TAB          0x002B  /* Tab                                        */
#define KC_SPC          0x002C  /* Space                                      */
#define KC_MINS         0x002D  /* - _                                        */
#define KC_EQL          0x002E  /* = +                                        */
#define KC_LBRC         0x002F  /* [ {                                        */
#define KC_RBRC         0x0030  /* ] }                                        */
#define KC_BSLS         0x0031  /* \ |                                        */
#define KC_SCLN         0x0033  /* ; :                                        */
#define KC_QUOT         0x0034  /* ' "                                        */
#define KC_GRV          0x0035  /* ` ~                                        */
#define KC_COMM         0x0036  /* , <                                        */
#define KC_DOT          0x0037  /* . >                                        */
#define KC_SLSH         0x0038  /* / ?                                        */
#define KC_CAPS         0x0039  /* Caps Lock                                  */

/* 功能键 F1–F12 */
#define KC_F1           0x003A
#define KC_F2           0x003B
#define KC_F3           0x003C
#define KC_F4           0x003D
#define KC_F5           0x003E
#define KC_F6           0x003F
#define KC_F7           0x0040
#define KC_F8           0x0041
#define KC_F9           0x0042
#define KC_F10          0x0043
#define KC_F11          0x0044
#define KC_F12          0x0045

/* 编辑/导航键 */
#define KC_PSCR         0x0046
#define KC_SCRL         0x0047
#define KC_PAUS         0x0048
#define KC_INS          0x0049
#define KC_HOME         0x004A
#define KC_PGUP         0x004B
#define KC_DEL          0x004C
#define KC_END          0x004D
#define KC_PGDN         0x004E
#define KC_RGHT         0x004F
#define KC_LEFT         0x0050
#define KC_DOWN         0x0051
#define KC_UP           0x0052

/* 小键盘（保留，PAD 模块可能需要） */
#define KC_NUM          0x0053
#define KC_PSLS         0x0054
#define KC_PAST         0x0055
#define KC_PMNS         0x0056
#define KC_PPLS         0x0057
#define KC_PENT         0x0058
#define KC_P1           0x0059
#define KC_P2           0x005A
#define KC_P3           0x005B
#define KC_P4           0x005C
#define KC_P5           0x005D
#define KC_P6           0x005E
#define KC_P7           0x005F
#define KC_P8           0x0060
#define KC_P9           0x0061
#define KC_P0           0x0062
#define KC_PDOT         0x0063

/* 修饰键（HID Usage 0xE0–0xE7） */
#define KC_LCTL         0x00E0
#define KC_LSFT         0x00E1
#define KC_LALT         0x00E2
#define KC_LGUI         0x00E3
#define KC_RCTL         0x00E4
#define KC_RSFT         0x00E5
#define KC_RALT         0x00E6
#define KC_RGUI         0x00E7

/* ------------------------------------------------------------------ *
 *  修饰键组合（QMK 风格键值域 0x0100–0x01FF）
 *    LSFT(kc)：左 Shift + 基础键码。符号层的 ~ ! @ # ... 用本段表达：
 *    例如 LSFT(KC_1) 展开为「左 Shift + 1」，Hid.c 解析成修饰位 + 键码。
 *    段内只取低 8 位作基础键，故 kc 必须是 0x00FF 以内的基础键码。
 * ------------------------------------------------------------------ */
#define QK_LSFT_BASE    0x0100
#define LSFT(kc)        (QK_LSFT_BASE | ((kc) & 0x00FF))
#define KC_IS_LSFT(kc)  (((kc) & 0xFF00) == QK_LSFT_BASE)

/* ------------------------------------------------------------------ *
 *  消费类控制（HID Usage Page 0x0C，Consumer）
 *    由 Hid.c 映射为 Consumer 报表 usage：
 *      KC_MUTE → 0x00E2 (Mute)
 *      KC_VOLU → 0x00E9 (Volume Increment)
 *      KC_VOLD → 0x00EA (Volume Decrement)
 *      媒体键 → 0x00B5/0x00B6/0x00B3/0x00CD 等
 * ------------------------------------------------------------------ */
#define KC_SYSTEM_POWER 0x00A5
#define KC_MUTE         0x00A8
#define KC_VOLU         0x00A9
#define KC_VOLD         0x00AA
#define KC_MNXT         0x00AB  /* 下一曲                                       */
#define KC_MPRV         0x00AC  /* 上一曲                                       */
#define KC_MSTP         0x00AD  /* 停止                                         */
#define KC_MPLY         0x00AE  /* 播放/暂停                                    */
#define KC_MSEL         0x00AF
#define KC_EJCT         0x00B0

#define KC_IS_CONSUMER(kc)  ((kc) >= 0x00A5 && (kc) <= 0x00B0)

/* ------------------------------------------------------------------ *
 *  层操作（QMK 值域）
 * ------------------------------------------------------------------ */
#define QK_MO_BASE      0x5220  /* MO(layer)：按住瞬时进入，抬起退出          */
#define QK_TG_BASE      0x5260  /* TG(layer)：按一下切换锁定                 */
#define QK_TO_BASE      0x5200  /* TO(layer)：切到指定层并停留               */
#define QK_DF_BASE      0x5240  /* DF(layer)：设定默认层                     */
#define QK_LAYER_MASK   0x001F

#define MO(layer)       (QK_MO_BASE | ((layer) & QK_LAYER_MASK))
#define TG(layer)       (QK_TG_BASE | ((layer) & QK_LAYER_MASK))
#define TO(layer)       (QK_TO_BASE | ((layer) & QK_LAYER_MASK))
#define DF(layer)       (QK_DF_BASE | ((layer) & QK_LAYER_MASK))

#define KC_IS_MO(kc)    (((kc) & 0xFFE0) == QK_MO_BASE)
#define KC_IS_TG(kc)    (((kc) & 0xFFE0) == QK_TG_BASE)
#define KC_IS_TO(kc)    (((kc) & 0xFFE0) == QK_TO_BASE)
#define KC_IS_DF(kc)    (((kc) & 0xFFE0) == QK_DF_BASE)

/* ------------------------------------------------------------------ *
 *  厂商自定义动作（不进 HID 报表，在 Keymap/Kbd 里拦截执行）
 * ------------------------------------------------------------------ */
#define QK_CUSTOM_BASE      0x7C00
#define KC_OS_TOGGLE        (QK_CUSTOM_BASE + 0)  /* Win/Mac 切换            */
#define KC_BT1              (QK_CUSTOM_BASE + 1)  /* 切到蓝牙通道 1          */
#define KC_BT2              (QK_CUSTOM_BASE + 2)  /* 切到蓝牙通道 2          */
#define KC_BT3              (QK_CUSTOM_BASE + 3)  /* 切到蓝牙通道 3（预留）  */
#define KC_LED_TEST         (QK_CUSTOM_BASE + 4)  /* 电量灯自检              */
#define KC_SLEEP_NOW        (QK_CUSTOM_BASE + 5)  /* 立即休眠                */
#define KC_IS_CUSTOM(kc)    ((kc) >= QK_CUSTOM_BASE && (kc) <= (QK_CUSTOM_BASE + 0xFF))

#endif /* __KEYCODES_H */
