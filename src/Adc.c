/********************************** (C) COPYRIGHT *******************************
 * File Name          : Adc.c
 * Description        : ADC 采样实现
 *******************************************************************************/

#include "Adc.h"
#include "BoardConfig.h"
#include "CH58x_common.h"

void Adc_Init(void)
{
    /* 模拟输入脚配为浮空输入（不带上拉/下拉，避免影响分压）。
     * 只配 A_SL(PA9) 与 A_BAT(PA4)：原理图上 V_ID 断链，且 PA12–PA15
     * 是列线 COL10/9/8/7，不能再配为 ADC（说明 C10）。 */
    GPIOA_ModeCfg(ADC_PIN_SLIDER | ADC_PIN_BAT, GPIO_ModeIN_Floating);

    /* 外部单通道采样：3.2M 采样时钟，PGA 0dB（1 倍，量程 0–VREF） */
    ADC_ExtSingleChSampInit(SampleFreq_3_2, ADC_PGA_0);

    /* 默认先选电池通道，避免悬空 */
    ADC_ChannelCfg(ADC_CH_BAT);
}

uint16_t Adc_ReadChannel(uint8_t ch)
{
    ADC_ChannelCfg(ch);
    /* 库函数内部完成启动/等待/读数，返回 12bit 结果 */
    return ADC_ExcutSingleConver();
}

uint16_t Adc_ReadAvg(uint8_t ch, uint8_t n)
{
    uint32_t sum = 0;
    uint8_t  i;

    if (n == 0)
    {
        n = 1;
    }
    for (i = 0; i < n; i++)
    {
        sum += Adc_ReadChannel(ch);
    }
    return (uint16_t)(sum / n);
}

uint16_t Adc_ReadLeftID(void)
{
    /* 原理图 V_ID 在主板侧 NC，无左右独立 ID 信号源（说明 C7/Q4）。
     * 接口保留以兼容 Module.c 的调用结构，恒返回 0 = 未接入。
     * MODULE_ID_ADC_ENABLE=1 且 Q4 改板后再接入窗口判定。 */
    return 0;
}

uint16_t Adc_ReadRightID(void)
{
    return 0;
}

uint16_t Adc_ReadSlider(void)
{
    return Adc_ReadAvg(ADC_CH_SLIDER, 8);
}

uint16_t Adc_ReadBattery(void)
{
    return Adc_ReadAvg(ADC_CH_BAT, 8);
}

uint16_t Adc_ReadBatteryMv(void)
{
    uint16_t counts = Adc_ReadBattery();
    uint32_t mv     = Adc_CountsToMv(counts);

    /* A_BAT 为 BAT+ 经 R8 1k / R7 2k 分压 = BAT+ × 2/3，
     * 引脚电压需 ×3/2 才得到电池电压（说明 C11/L5）。 */
    mv = (mv * BAT_DIV_MUL) / BAT_DIV_DIV;
    return (uint16_t)mv;
}

uint16_t Adc_CountsToMv(uint16_t counts)
{
    /* mV = counts / 4095 * 3300 */
    return (uint16_t)(((uint32_t)counts * ADC_VREF_MV) / ADC_FULL_SCALE);
}
