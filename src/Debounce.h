/********************************** (C) COPYRIGHT *******************************
 * File Name          : Debounce.h
 * Description        : 时间戳去抖器（说明书 4.1 节算法）
 *
 *   特点：
 *     - 按下立即响应（DOWN 阈值短，5ms），抬起延迟判定（UP 阈值长，10ms），
 *       以此吸收磁吸触点在振动/插拔瞬间的毫秒级瞬断。
 *     - 纯逻辑，只依赖 stdint.h，可脱离硬件做单元测试（tests/logic_test.py）。
 *
 *   用法：每个物理按键一个 DebounceKey_t；
 *         Matrix_Scan() 每 1ms 采到原始电平后调用 Debounce_Update()；
 *         返回 1 表示“稳定态发生了变化”，调用方据此产生按键事件。
 *******************************************************************************/

#ifndef __DEBOUNCE_H
#define __DEBOUNCE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 单个按键的去抖状态 */
typedef struct
{
    uint8_t  raw;       /* 最近一次采样到的原始电平（1=按下，0=抬起） */
    uint8_t  stable;    /* 去抖后的稳定电平                          */
    uint32_t t_edge;    /* raw 最近一次变化的时间戳（ms）             */
} DebounceKey_t;

/* 初始化：全部清零 */
void Debounce_Init(DebounceKey_t *k);

/* 更新一个按键。
 *   raw      : 本次原始电平（1=按下）
 *   now_ms   : 当前毫秒时间戳
 *   down_ms  : 按下去抖阈值（ms）
 *   up_ms    : 抬起去抖阈值（ms）
 *   out      : 输出：稳定电平（可为 NULL）
 * 返回：1 = 稳定态本次发生变化；0 = 无变化 */
uint8_t Debounce_Update(DebounceKey_t *k, uint8_t raw, uint32_t now_ms,
                        uint16_t down_ms, uint16_t up_ms, uint8_t *out);

#ifdef __cplusplus
}
#endif

#endif /* __DEBOUNCE_H */
