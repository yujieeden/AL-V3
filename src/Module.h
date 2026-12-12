/********************************** (C) COPYRIGHT *******************************
 * File Name          : Module.h
 * Description        : 4.2 键盘 —— 左右磁吸模块识别与热插拔换图（4.2 节）
 *
 *   原理：模块内预置不同分压电阻，F 区 / PAD 在位置识别脚上输出不同电压。
 *   主控周期采样左右两路 ID ADC，落在某模块窗口即判定该侧类型；用“窗口 +
 *   迟滞 + 连续 N 次一致”抗触点抖动。确认变化后切换布局槽位 A/B。
 *
 *   ⚠ 原理图 V_ID 在主板侧 NC（说明 C7/Q4），当前无左右 ID 信号源：
 *     识别退化为“未接入/已接入”二态占位，窗口判定由
 *     MODULE_ID_ADC_ENABLE 编译开关保留，待改板后启用。
 *
 *   模块无源、拔掉即开路 → 该侧读数离开窗口 → 判为 MOD_NONE，键图只留主体。
 *   不做“模块离线清键”，矩阵方案下拔掉模块不会产生按键。
 *******************************************************************************/

#ifndef __MODULE_H
#define __MODULE_H

#include <stdint.h>
#include "BoardConfig.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 初始化：采样一次并确定初始布局。 */
void Module_Init(void);

/* 周期任务（约每 10ms 调用一次）：采样 → 迟滞 → 连续确认 → 必要时换图。 */
void Module_Task(void);

/* 查询某侧当前确认的模块类型。 */
ModuleType_t Module_GetType(Side_t side);

/* 当前布局槽位（由左右模块组合推导）。 */
LayoutSlot_t Module_GetLayout(void);

/* 最近一次是否检测到“两侧同时有效”异常（优先左处理）。返回 1 表示异常。 */
uint8_t Module_HasConflict(void);

/* 换图 100ms 锁：期间矩阵事件只记账不转发（MODULE_SWAP_LOCK_MS）。 */
uint8_t Module_IsSwapLocked(void);

#ifdef __cplusplus
}
#endif

#endif /* __MODULE_H */
