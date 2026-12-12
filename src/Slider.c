/********************************** (C) COPYRIGHT *******************************
 * File Name          : Slider.c
 * Description        : 音量滑阻解析实现
 *******************************************************************************/

#include "Slider.h"
#include "Adc.h"
#include "BoardConfig.h"
#include "Kbd.h"

static SliderStepCb_t s_cb;
static uint8_t        s_present;
static uint16_t       s_baseline;
static uint16_t       s_last_raw;
static uint32_t       s_last_sample_tick;
static uint32_t       s_last_step_tick;
static uint32_t       s_idle_tick;

void Slider_Init(void)
{
    s_cb              = 0;
    s_present         = 0;
    s_baseline        = 0;
    s_last_raw        = 0;
    s_last_sample_tick = KB_Tick;
    s_last_step_tick  = KB_Tick;
    s_idle_tick       = KB_Tick;
}

void Slider_SetStepCallback(SliderStepCb_t cb)
{
    s_cb = cb;
}

uint8_t Slider_IsPresent(void)
{
    return s_present;
}

void Slider_Task(void)
{
    uint16_t v;
    uint32_t now;
    int32_t  diff;

    now = KB_Tick;
    if ((uint32_t)(now - s_last_sample_tick) < ADC_SLIDER_PERIOD_MS)
    {
        return;
    }
    s_last_sample_tick = now;

    v = Adc_ReadSlider();

    /* 在位判定：1–4V 窗口（用 counts 表示） */
    if (v < ADC_TH_SLIDER_LOW || v > ADC_TH_SLIDER_HIGH)
    {
        /* 未接入：忽略并清基准，插拔时不产生误触 */
        s_present  = 0;
        s_baseline = 0;
        s_last_raw = v;
        return;
    }

    if (!s_present)
    {
        /* 首次进入有效区：建立基准 */
        s_present  = 1;
        s_baseline = v;
        s_last_raw = v;
        s_idle_tick = now;
        return;
    }

    diff = (int32_t)v - (int32_t)s_baseline;

    /* 迟滞：小于迟滞量视为噪声 */
    if (diff > SLIDER_HYST_COUNTS || diff < -SLIDER_HYST_COUNTS)
    {
        /* 位移超过一步阈值且限速允许，才发一次步进 */
        if ((diff >= SLIDER_STEP_COUNTS || diff <= -SLIDER_STEP_COUNTS) &&
            (uint32_t)(now - s_last_step_tick) >= (1000U / SLIDER_RATE_LIMIT_HZ))
        {
            int8_t dir = (diff > 0) ? 1 : -1;
            if (s_cb != 0)
            {
                s_cb(dir);
            }
            s_baseline      = v;        /* 基准跟随当前值 */
            s_last_step_tick = now;
        }
        s_idle_tick = now;              /* 有位移，刷新静止计时 */
    }
    else
    {
        /* 静止 200ms 重设基准，消除缓慢漂移 */
        if ((uint32_t)(now - s_idle_tick) >= SLIDER_IDLE_RESET_MS)
        {
            s_baseline  = v;
            s_idle_tick = now;
        }
    }

    s_last_raw = v;
}
