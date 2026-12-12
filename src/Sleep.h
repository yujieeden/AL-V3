/********************************** (C) COPYRIGHT *******************************
 * File Name          : Sleep.h
 * Description        : 4.2 键盘 —— 休眠与唤醒（4.7 节）
 *
 *   分级策略：BLE 连接/ USB 模式不深睡（只降灯与扫描频率）；广播中/未连接
 *   空闲 5 分钟后进深睡（RAM 保持），矩阵列线配唤醒源。
 *   进入序列（顺序不能换）：发空报表 → 关灯 → 停扫描/ADC → 配唤醒源 → 进低功耗。
 *   唤醒后需完整重置协议栈并回放首键缓存（首键不丢字是量产硬指标）。
 *   框架阶段：进入序列已实现，真正的 LowPower_Sleep 与唤醒后重初始化受
 *   “深度睡眠需实测”约束，用 SLEEP_REAL_ENTER 开关控制，默认不真正断电。
 *******************************************************************************/

#ifndef __SLEEP_H
#define __SLEEP_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void Sleep_Init(void);
void Sleep_Task(void);          /* 空闲计时，超时进入深睡 */
void Sleep_Enter(void);         /* 立即进入（自定义键/DevMgr 调用） */
void Sleep_NotifyActivity(void);/* 有按键/滑阻/USB 事件时清零空闲计时 */

/* 唤醒中断向量（列线下降沿，进入序列中注册） */
void GPIOA_IRQHandler(void);
void GPIOB_IRQHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* __SLEEP_H */
