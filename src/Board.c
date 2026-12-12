/********************************** (C) COPYRIGHT *******************************
 * File Name          : Board.c
 * Description        : 4.2 键盘 —— 驱动层板级封装实现
 *******************************************************************************/

#include "Board.h"
#include "BoardConfig.h"
#include "CH58x_common.h"
#include <string.h>

/* ------------------------------------------------------------------ *
 *  物理列 -> (端口, 引脚) 映射表
 *  逻辑列顺序：本地 15 列 COL1..COL15 + 共享模块列 MOD_COL1..MOD_COL4 = 19
 *  表体由 BoardConfig.h 的 COL_PIN_MAP_INIT 给出，改硬件只改配置头。
 * ------------------------------------------------------------------ */
static const ColPin_t s_col_pin[COL_TOTAL] = { COL_PIN_MAP_INIT };

/* 行引脚表（PB0..PB4） */
static const uint32_t s_row_pin[ROW_TOTAL] =
{
    ROW1_PIN, ROW2_PIN, ROW3_PIN, ROW4_PIN, ROW5_PIN
};

void Board_RowsAllHigh(void)
{
    GPIOB_SetBits(ROW_ALL_PINS);
}

void Board_DriveRowLow(uint8_t row)
{
    if (row >= ROW_TOTAL)
    {
        return;
    }
    /* 先把所有行拉高，再单独把目标行拉低：
     * 用 SetBits/ResetBits（写 OUT/CLR 寄存器）是原子位操作，
     * 行切换不会留下"残行"造成鬼键（说明书 4.1 实现要点）。 */
    GPIOB_SetBits(ROW_ALL_PINS);
    GPIOB_ResetBits(s_row_pin[row]);
}

uint32_t Board_ReadCols(void)
{
    uint32_t pa;
    uint32_t pb;
    uint32_t map = 0;
    uint8_t  c;

    /* 两个端口各读一次，再映射到 19 位逻辑列图，避免逐列读寄存器 */
    pa = GPIOA_ReadPortPin(COL_A_ALL_PINS);
    pb = GPIOB_ReadPortPin(COL_B_ALL_PINS);

    for (c = 0; c < COL_TOTAL; c++)
    {
        uint32_t v = s_col_pin[c].is_b ? pb : pa;
        if (v & s_col_pin[c].pin)
        {
            map |= (1u << c);
        }
    }
    return map;
}

void Board_MatrixInit(void)
{
    /* 行线：推挽输出 */
    GPIOB_ModeCfg(ROW_ALL_PINS, GPIO_ModeOut_PP_5mA);

    /* 列线：上拉输入（按下时被行线拉低，读到 0），跨 GPIOA/GPIOB 两端口 */
    GPIOA_ModeCfg(COL_A_ALL_PINS, GPIO_ModeIN_PU);
    GPIOB_ModeCfg(COL_B_ALL_PINS, GPIO_ModeIN_PU);

    /* 充电状态 STAT：开漏输出 + 小板 R6 上拉，配为上拉输入（说明 C14） */
    GPIOB_ModeCfg(CHG_STAT_PIN, GPIO_ModeIN_PU);

    /* 初始所有行拉高，避免上电瞬间误判 */
    Board_RowsAllHigh();
}

uint8_t Board_ReadSwitch(void)
{
    /* 原理图上无 MCU 可读的电源三态开关（说明 C12/Q8）：PB5 实为 LED1。
     * 接口保留以兼容现有调用方，恒返回 0（未开）。 */
    return 0;
}

uint8_t Board_ReadChgStat(void)
{
    /* STAT 低=充电中；2Hz 翻转=安全定时器超时。返回当前电平（1=高） */
    return (GPIOB_ReadPortPin(CHG_STAT_PIN) != 0) ? 1u : 0u;
}

void Board_DelayUs(uint16_t us)
{
    mDelayuS(us);
}

void Board_DelayMs(uint16_t ms)
{
    mDelaymS(ms);
}

void Board_DebugInit(void)
{
#if KB_DEBUG_UART
    /* UART1 默认在 PA8/PA9，重映射到 PB12(RX)/PB13(TX)，对应 6pin 调试口 */
    GPIOPinRemap(ENABLE, RB_PIN_UART1);
    GPIOB_ModeCfg(GPIO_Pin_12, GPIO_ModeIN_PU);        /* RXD1_ */
    GPIOB_ModeCfg(GPIO_Pin_13, GPIO_ModeOut_PP_5mA);   /* TXD1_ */
    UART1_DefInit();
    UART1_BaudRateCfg(115200);
#endif
}

void Board_Log(const char *s)
{
#if KB_DEBUG_UART
    if (s != 0)
    {
        UART1_SendString((uint8_t *)s, (uint16_t)strlen(s));
    }
#else
    (void)s;
#endif
}
