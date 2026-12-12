/********************************** (C) COPYRIGHT *******************************
 * File Name          : Adc.h
 * Description        : 4.2 键盘 —— ADC 采样（位置识别 / 滑阻 / 电量）
 *
 *   通道分配（见 BoardConfig.h 第四节，按原理图裁定）：
 *     滑阻 A_SL  = PA9  / AIN13 / CH_EXTIN_13
 *     电量 A_BAT = PA4  / AIN0  / CH_EXTIN_0
 *   说明：原理图上 V_ID 在主板侧 NC，无左右独立 ID 信号源；PA12–PA15
 *   是列线 COL10/9/8/7，不能配为 ADC。左右 ID 接口保留为兼容占位，
 *   待 Q4 改板后再启用窗口判定。
 *******************************************************************************/

#ifndef __ADC_H
#define __ADC_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化 ADC（外部单通道采样）并把 2 个模拟脚配为浮空输入 */
void Adc_Init(void);

/* 读指定通道一次（12bit，0–4095） */
uint16_t Adc_ReadChannel(uint8_t ch);

/* 读指定通道 n 次取均值 */
uint16_t Adc_ReadAvg(uint8_t ch, uint8_t n);

/* 便捷接口 */
uint16_t Adc_ReadLeftID(void);      /* 左模块位置识别（无信号源，占位返回 0） */
uint16_t Adc_ReadRightID(void);     /* 右模块位置识别（无信号源，占位返回 0） */
uint16_t Adc_ReadSlider(void);      /* 滑阻 */
uint16_t Adc_ReadBattery(void);     /* 电池分压 counts */

/* 电池电压（mV）：8 次平均 → 引脚电压 → ×3/2 分压还原 */
uint16_t Adc_ReadBatteryMv(void);

/* ADC counts -> 引脚毫伏（3.3V 参考、12bit，PGA=0dB） */
uint16_t Adc_CountsToMv(uint16_t counts);

#ifdef __cplusplus
}
#endif

#endif /* __ADC_H */
