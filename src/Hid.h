/********************************** (C) COPYRIGHT *******************************
 * File Name          : Hid.h
 * Description        : 4.2 键盘 —— HID 报表构建（协议层核心）
 *
 *   输入是“已经解析并过滤好的键码列表”（只含修饰键 0xE0–0xE7 与普通键
 *   0x04–0x63），输出标准 HID 报表。层键/自定义键/消费键在进入这里之前
 *   已被 Kbd.c 分流，因此本模块是纯逻辑，可脱离硬件做单元测试。
 *
 *   Win/Mac 重映射（说明书 4.4）：在修饰键码层面交换
 *     LGUI(0xE3) <-> LALT(0xE2)
 *     RGUI(0xE7) <-> RALT(0xE6)
 *   这样物理印字 Win/Alt 在 mac 下分别表现为 Cmd/Option，且左右侧都覆盖。
 *******************************************************************************/

#ifndef __HID_H
#define __HID_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HID_6KRO_MAX_KEYS   6

/* 构建 6KRO 报表（8 字节：modifier + reserved + 6 键）。
 *   keys   : 键码数组（修饰键/普通键）
 *   n      : 元素个数
 *   os_mac : 1=mac 模式做修饰键交换，0=win 原样
 *   report : 输出 8 字节
 * 超过 6 个普通键时按“先到先得”丢弃多余（6KRO 固有上限）。 */
void Hid_Build6KRO(const uint16_t *keys, uint8_t n, uint8_t os_mac, uint8_t *report);

/* 构建 NKRO 位图报表（14 字节：1 字节 modifier + 13 字节键位图）。
 * keycode 0x04..0x67 映射到 96 个键位。 */
void Hid_BuildNKRO(const uint16_t *keys, uint8_t n, uint8_t os_mac, uint8_t *report);

/* 修饰键交换（供测试单独调用）。非修饰键原样返回。 */
uint16_t Hid_ApplyOSRemap(uint16_t kc, uint8_t os_mac);

#ifdef __cplusplus
}
#endif

#endif /* __HID_H */
