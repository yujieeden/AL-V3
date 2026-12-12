/********************************** (C) COPYRIGHT *******************************
 * File Name          : Board.h
 * Description        : 4.2 键盘 —— 驱动层板级封装
 *
 *   把“行驱动 / 列读取 / 开关检测 / 调试串口 / 微秒延时”这些直接碰寄存器
 *   的操作集中到这里。核心层 Kbd.c 只调用本文件函数，不关心具体端口。
 *   这样换脚、换板只改 Board.c / BoardConfig.h。
 *******************************************************************************/

#ifndef __BOARD_H
#define __BOARD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 行线全拉高（列线上拉，未选中行都给高，避免鬼键） */
void Board_RowsAllHigh(void);

/* 只把第 row 行拉低，其余行拉高（row: 0..ROW_TOTAL-1） */
void Board_DriveRowLow(uint8_t row);

/* 读取当前 19 列电平，返回逻辑位图（bit c = 第 c 列，1=高电平未按下） */
uint32_t Board_ReadCols(void);

/* 配置矩阵 GPIO：行推挽输出、列上拉输入，并初始化全高 */
void Board_MatrixInit(void);

/* 读电源开关（返回 1=开）。原理图无对应硬件（C12/Q8），恒返回 0。 */
uint8_t Board_ReadSwitch(void);

/* 读充电状态 STAT(PB19) 电平：1=高，0=低=充电中（说明 L7/C14） */
uint8_t Board_ReadChgStat(void);

/* 微秒 / 毫秒延时 */
void Board_DelayUs(uint16_t us);
void Board_DelayMs(uint16_t ms);

/* 调试串口初始化（PB12/PB13，115200；KB_DEBUG_UART=0 时为空实现） */
void Board_DebugInit(void);
void Board_Log(const char *s);

#ifdef __cplusplus
}
#endif

#endif /* __BOARD_H */
