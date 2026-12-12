/********************************** (C) COPYRIGHT *******************************
 * File Name          : Sleep.c
 * Description        : 休眠与唤醒实现
 *******************************************************************************/

#include "Sleep.h"
#include "BoardConfig.h"
#include "Kbd.h"
#include "Led.h"
#include "Board.h"
#include "DevMgr.h"
#include "AppConfig.h"
#include "CH58x_common.h"

/* 是否真正进入硬件低功耗。框架阶段默认 0：只做"进入序列"并记录，
 * 避免在未实测唤醒时序的板子上深睡后无法唤醒。实测通过后置 1（Q20）。 */
#ifndef SLEEP_REAL_ENTER
#define SLEEP_REAL_ENTER    0
#endif

/* 唤醒源：列线下降沿（行线已全部拉低，任意键按下把列线拉低）。
 * GPIOA 的 12 条列线全部支持中断；GPIOB 的 ITModeCfg 只覆盖
 * PB0–PB15 / PB22–PB23（CH58x_gpio.h），故 MOD_COL1/2(PB16/17)、
 * COL12/13(PB20/21) 暂不作为唤醒源，待 Q20 确认唤醒源后补齐。 */
#define WAKE_COL_A_PINS     COL_A_ALL_PINS
#define WAKE_COL_B_PINS     (GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_22)

static uint32_t s_last_activity;

/* 唤醒后恢复扫描与状态（供两个 GPIO 中断向量共用） */
static void sleep_wakeup(void)
{
    GPIOA_ClearITFlagBit(WAKE_COL_A_PINS);
    GPIOB_ClearITFlagBit(WAKE_COL_B_PINS);
    PFIC_DisableIRQ(GPIO_A_IRQn);
    PFIC_DisableIRQ(GPIO_B_IRQn);

    /* 行线恢复全高，重新启用 1ms 扫描节拍 */
    Board_RowsAllHigh();
    PFIC_EnableIRQ(TMR0_IRQn);
    Sleep_NotifyActivity();
    DevMgr_SetState(ST_BLE_ADV);
}

void GPIOA_IRQHandler(void)
{
    sleep_wakeup();
}

void GPIOB_IRQHandler(void)
{
    sleep_wakeup();
}

void Sleep_Init(void)
{
    s_last_activity = KB_Tick;
}

void Sleep_NotifyActivity(void)
{
    s_last_activity = KB_Tick;
}

void Sleep_Task(void)
{
    /* 有键按下时视为活跃 */
    if (KB_Report[0] != 0 || KB_Report[2] != 0)
    {
        s_last_activity = KB_Tick;
    }

    /* 空闲超时 → 深睡（USB 模式不深睡，避免总线挂起/枚举丢失） */
    if (DevMgr_GetState() != ST_USB &&
        DevMgr_GetState() != ST_SLEEP &&
        (uint32_t)(KB_Tick - s_last_activity) >= IDLE_SLEEP_TIMEOUT_MS)
    {
        Sleep_Enter();
    }
}

void Sleep_Enter(void)
{
    Board_Log("sleep: enter\r\n");

    /* 1) 发空报表释放所有键态，避免主机端卡键 */
    KB_ResetReport();

    /* 2) 进睡前把待落盘配置强制写入（报告 3.1：Config_Flush 接线） */
    Config_Flush();

    /* 3) 关灯 */
    Led_AllOff();

    /* 4) 停扫描：关 TMR0 1ms 中断 */
    PFIC_DisableIRQ(TMR0_IRQn);

    /* 5) 行线全部输出低，列线改上拉输入 + 下降沿中断（任意键按下即唤醒） */
    GPIOB_ResetBits(ROW_ALL_PINS);
    GPIOA_ModeCfg(COL_A_ALL_PINS, GPIO_ModeIN_PU);
    GPIOB_ModeCfg(COL_B_ALL_PINS, GPIO_ModeIN_PU);
    GPIOA_ITModeCfg(WAKE_COL_A_PINS, GPIO_ITMode_FallEdge);
    GPIOB_ITModeCfg(WAKE_COL_B_PINS, GPIO_ITMode_FallEdge);
    GPIOA_ClearITFlagBit(WAKE_COL_A_PINS);
    GPIOB_ClearITFlagBit(WAKE_COL_B_PINS);
    PFIC_EnableIRQ(GPIO_A_IRQn);
    PFIC_EnableIRQ(GPIO_B_IRQn);

    /* 6) 状态迁移 */
    DevMgr_SetState(ST_SLEEP);

#if SLEEP_REAL_ENTER
    /* 进入深睡（RAM 保持）。参数 rm 为需保留的 RAM 块掩码，实测确认。 */
    LowPower_Sleep(0);
#else
    /* 框架阶段：不真正断电，恢复扫描以便继续调试（Q20 未关闭） */
    sleep_wakeup();
#endif
}
