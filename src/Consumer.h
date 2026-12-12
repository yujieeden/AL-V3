/********************************** (C) COPYRIGHT *******************************
 * File Name          : Consumer.h
 * Description        : 4.2 键盘 —— 消费类控制通道（HID Usage Page 0x0C）
 *
 *   背景（说明书 4.8 节）：原固件没有消费类报表通道，FN 层里的静音/音量
 *   媒体键无处可发。本模块把 QMK 风格的消费类键码翻译成 HID Consumer
 *   usage，并构建 2 字节消费类报表（小端 16bit usage）。
 *
 *   消费类 usage 约定：
 *     静音 Mute              0x00E2
 *     音量 + Volume Increment 0x00E9
 *     音量 - Volume Decrement 0x00EA
 *     下一曲 Scan Next Track  0x00B5
 *     上一曲 Scan Prev Track  0x00B6
 *     停止 Stop               0x00B7
 *     播放/暂停 Play/Pause    0x00CD
 *     弹出 Eject              0x00B8
 *
 *   ⚠ 消费类报表要真正送到主机，USB 侧需在描述符里增加 Top-Level
 *     Collection(Consumer)、BLE 侧需在 Report Map 增加第二个 Report。
 *     这属于硬件/协议栈改动，框架阶段先构建好报表并提供发送钩子，
 *     端点接入在二期完成（见 README 里程碑 M5）。
 *******************************************************************************/

#ifndef __CONSUMER_H
#define __CONSUMER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CONSUMER_USAGE_MUTE     0x00E2
#define CONSUMER_USAGE_VOL_UP   0x00E9
#define CONSUMER_USAGE_VOL_DN   0x00EA
#define CONSUMER_USAGE_NEXT     0x00B5
#define CONSUMER_USAGE_PREV     0x00B6
#define CONSUMER_USAGE_STOP     0x00B7
#define CONSUMER_USAGE_PLAY     0x00CD
#define CONSUMER_USAGE_EJECT    0x00B8

/* 消费类键码 → usage；返回 0 表示不是消费类键。
 * kc 为本工程 Keycodes.h 里的 KC_MUTE/KC_VOLU/... 段（0x00A5..0x00B0）。 */
uint16_t Consumer_KeycodeToUsage(uint16_t kc);

/* 构建 2 字节消费类报表（小端）：report[0]=usage&0xFF, report[1]=usage>>8。
 * usage=0 表示“松开”（全 0 报表）。 */
void Consumer_BuildReport(uint16_t usage, uint8_t *report);

#ifdef __cplusplus
}
#endif

#endif /* __CONSUMER_H */
