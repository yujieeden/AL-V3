/********************************** (C) COPYRIGHT *******************************
 * File Name          : Led.h
 * Description        : 4.2 键盘 —— 电量指示灯 / 状态闪烁图案（2.6、4.9 节）
 *
 *   前 4 颗单色灯按电压分档显示电量（0-25/25-50/50-75/75-100 → 1-4 颗），
 *   第 5 颗(LED5/CapsLk) 由主机下发的 KB_LED_State 驱动。
 *   单色灯靠"闪烁次数/组合"表达状态（Win/Mac、BT1/BT2、故障等）。
 *   充电灯由电源 IC 直驱，本模块读 STAT 做三态判据，不直接驱动。
 *******************************************************************************/

#ifndef __LED_H
#define __LED_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void Led_Init(void);
void Led_Task(void);

/* 按电量百分比点亮对应颗数（左闭右开分档）。 */
void Led_ShowBattery(uint8_t pct);

/* 5 颗一起闪 times 次（Win/Mac、通道切换、故障提示用）。 */
void Led_Blink(uint8_t times);

/* 全灭。 */
void Led_AllOff(void);

/* 充电指示灯占位（由电源 IC 直驱，这里仅保留接口）。
 * STAT 三态由 Led_Task() 轮询判定。 */
void Led_SetCharging(uint8_t on);

/* 充电状态：0=完成/未充，1=充电中，2=安全定时器超时（2Hz） */
uint8_t Led_GetChargingState(void);

#ifdef __cplusplus
}
#endif

#endif /* __LED_H */
