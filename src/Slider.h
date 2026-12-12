/********************************** (C) COPYRIGHT *******************************
 * File Name          : Slider.h
 * Description        : 4.2 键盘 —— 音量滑阻解析（4.8 节）
 *
 *   采样：ADC_SLIDER（PA14）以 100Hz 采样，8 次滑动平均 + 迟滞。
 *   逻辑：不做绝对位置映射（避免模块翻转后方向相反），而是判“拨动一格”：
 *     记录基准 V0，位移超过 STEP_DELTA 且方向确定才发一次步进，
 *     随后把基准更新为当前值；静止 200ms 自动重设基准。
 *   限速：最快 20 步/秒，防快速拨动刷屏。
 *   在位判定：行程电压落在 1–4V 窗口内；区间外判未接入，忽略并清基准。
 *******************************************************************************/

#ifndef __SLIDER_H
#define __SLIDER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 步进回调：dir=+1 音量增，-1 音量减 */
typedef void (*SliderStepCb_t)(int8_t dir);

void Slider_Init(void);
void Slider_Task(void);
void Slider_SetStepCallback(SliderStepCb_t cb);

/* 滑阻是否在位 */
uint8_t Slider_IsPresent(void);

#ifdef __cplusplus
}
#endif

#endif /* __SLIDER_H */
