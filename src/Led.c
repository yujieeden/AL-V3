/********************************** (C) COPYRIGHT *******************************
 * File Name          : Led.c
 * Description        : 指示灯实现
 *
 *   5 颗灯的引脚按原理图裁定（说明 C13、清单#47–51）：
 *     LED1..3 = PB5/PB6/PB7，LED4 = PA10，LED5(CapsLk) = PB18。
 *   跨 GPIOA/GPIOB 两端口，故用查表式端口映射；前 4 颗用于电量分档，
 *   第 5 颗由 KB_LED_State 的 CapsLock 位驱动。
 *   充电状态 STAT(PB19) 的三态判据在本模块轮询（说明 L7/C14）。
 *******************************************************************************/

#include "Led.h"
#include "BoardConfig.h"
#include "Board.h"
#include "Kbd.h"
#include "CH58x_common.h"

/* 充电状态三态（说明 L7/C14） */
#define CHG_IDLE        0       /* 高电平：完成或未充（Q16 未裁定"高≠充满"） */
#define CHG_CHARGING    1       /* 低电平：充电中                          */
#define CHG_TIMEOUT     2       /* 2Hz 翻转：安全定时器超时                 */

/* 查表式端口映射：is_a=1 表示 GPIOA，0 表示 GPIOB */
static const uint8_t  s_led_is_a[LED_NUM] = {0, 0, 0, 1, 0};
static const uint32_t s_led_pin[LED_NUM]  =
{
    LED1_PIN, LED2_PIN, LED3_PIN, LED4_PIN, LED5_PIN
};

static uint8_t  s_level;        /* 当前点亮的灯数 0..BAT_LED_NUM         */
static uint8_t  s_blink_left;   /* 剩余闪烁次数（成对：亮/灭）          */
static uint8_t  s_blink_on;     /* 闪烁当前相位                         */
static uint32_t s_blink_tick;   /* 闪烁节拍                             */

/* STAT 三态检测状态 */
static uint8_t  s_chg_last;
static uint8_t  s_chg_edges;
static uint8_t  s_chg_state;
static uint32_t s_chg_edge_tick;
static uint32_t s_chg_tick;

/* 单颗灯输出（i: 0..LED_NUM-1） */
static void led_write(uint8_t i, uint8_t on)
{
    uint32_t pin;
    uint8_t  is_a;

    if (i >= LED_NUM)
    {
        return;
    }
    pin  = s_led_pin[i];
    is_a = s_led_is_a[i];

    if (is_a)
    {
        if (on == LED_ON_LEVEL) GPIOA_SetBits(pin); else GPIOA_ResetBits(pin);
    }
    else
    {
        if (on == LED_ON_LEVEL) GPIOB_SetBits(pin); else GPIOB_ResetBits(pin);
    }
}

void Led_Init(void)
{
    /* 5 颗灯配推挽输出，初始全灭（跨两端口，逐颗配置） */
    uint8_t i;
    for (i = 0; i < LED_NUM; i++)
    {
        if (s_led_is_a[i])
        {
            GPIOA_ModeCfg(s_led_pin[i], GPIO_ModeOut_PP_5mA);
        }
        else
        {
            GPIOB_ModeCfg(s_led_pin[i], GPIO_ModeOut_PP_5mA);
        }
    }

    s_level         = 0;
    s_blink_left    = 0;
    s_blink_on      = 0;
    s_blink_tick    = 0;
    s_chg_last      = Board_ReadChgStat();
    s_chg_edges     = 0;
    s_chg_state     = (s_chg_last == 0) ? CHG_CHARGING : CHG_IDLE;
    s_chg_edge_tick = KB_Tick;
    s_chg_tick      = KB_Tick;
    Led_AllOff();
}

void Led_AllOff(void)
{
    uint8_t i;
    for (i = 0; i < LED_NUM; i++)
    {
        led_write(i, 0);
    }
    s_level = 0;
}

void Led_ShowBattery(uint8_t pct)
{
    uint8_t n;
    uint8_t i;

    /* 左闭右开分档：0-25→1，25-50→2，50-75→3，75-100→4。
     * 只驱动前 BAT_LED_NUM 颗，第 5 颗留给 CapsLock（说明 C13）。 */
    if (pct < BAT_LED1_TH_PCT)       n = 1;
    else if (pct < BAT_LED2_TH_PCT)  n = 2;
    else if (pct < BAT_LED3_TH_PCT)  n = 3;
    else                             n = BAT_LED_NUM;

    s_level = n;
    for (i = 0; i < BAT_LED_NUM; i++)
    {
        led_write(i, (i < n) ? LED_ON_LEVEL : 0);
    }
}

void Led_Blink(uint8_t times)
{
    s_blink_left = (uint8_t)(times * 2u);  /* 每次含亮/灭两个相位 */
    s_blink_on   = 0;
    s_blink_tick = KB_Tick;
    Led_AllOff();
}

void Led_SetCharging(uint8_t on)
{
    /* 小板充电灯由电源 IC(U2) 直驱，MCU 无控制对象；STAT 只读不写。
     * 三态判据已落在 Led_Task() 的 STAT 轮询，本接口保留兼容占位。 */
    (void)on;
}

uint8_t Led_GetChargingState(void)
{
    return s_chg_state;
}

/* STAT 三态判据：100ms 采样，2Hz 翻转（半周期 250ms）连续 3 次判超时。
 * 低=充电中，稳定高=完成/未充（"高≠充满"需 VBUS 判据，Q16 待确认）。 */
static void charging_task(void)
{
    uint8_t  v;
    uint32_t dt;

    if ((uint32_t)(KB_Tick - s_chg_tick) < 100u)
    {
        return;
    }
    s_chg_tick = KB_Tick;
    v = Board_ReadChgStat();

    if (v != s_chg_last)
    {
        dt = (uint32_t)(KB_Tick - s_chg_edge_tick);
        /* 2Hz 方波半周期 250ms，100ms 节拍下允许 200–300ms */
        if (dt >= 200u && dt <= 300u)
        {
            if (s_chg_edges < 255u)
            {
                s_chg_edges++;
            }
        }
        else
        {
            s_chg_edges = 0;
        }
        s_chg_last      = v;
        s_chg_edge_tick = KB_Tick;
    }
    else if ((uint32_t)(KB_Tick - s_chg_edge_tick) >= 1000u)
    {
        /* 1s 无翻转：退出超时态，按稳定电平归类，并清边沿计数 */
        s_chg_edges = 0;
        s_chg_edge_tick = KB_Tick;
        if (s_chg_state != CHG_TIMEOUT)
        {
            s_chg_state = (v == 0) ? CHG_CHARGING : CHG_IDLE;
        }
    }

    if (s_chg_edges >= 3u)
    {
        if (s_chg_state != CHG_TIMEOUT)
        {
            s_chg_state = CHG_TIMEOUT;
            Led_Blink(5);       /* 超时态告警提示（说明 3.4 灯语） */
        }
    }
    else if (s_chg_state != CHG_TIMEOUT)
    {
        s_chg_state = (v == 0) ? CHG_CHARGING : CHG_IDLE;
    }
}

void Led_Task(void)
{
    charging_task();

    /* 闪烁状态机：每 100ms 翻转一次相位 */
    if (s_blink_left > 0)
    {
        if ((uint32_t)(KB_Tick - s_blink_tick) >= 100u)
        {
            uint8_t i;
            s_blink_tick = KB_Tick;
            s_blink_on   = s_blink_on ? 0u : 1u;

            if (s_blink_on)
            {
                for (i = 0; i < LED_NUM; i++)
                {
                    led_write(i, LED_ON_LEVEL);
                }
            }
            else
            {
                Led_AllOff();
            }
            s_blink_left--;
        }
    }
    else
    {
        /* 非闪烁期：LED5 由主机下发的 KB_LED_State CapsLock 位驱动
         * （报告 3.1「KB_LED_State 驱动」） */
        led_write(LED_NUM - 1u, (KB_LED_State & 0x02u) ? LED_ON_LEVEL : 0);
    }
}
