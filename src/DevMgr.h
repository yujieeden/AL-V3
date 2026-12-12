/********************************** (C) COPYRIGHT *******************************
 * File Name          : DevMgr.h
 * Description        : 4.2 键盘 —— 全局设备状态机（说明书 3.3–3.6）
 *
 *   所有状态归 DevMgr 统一管理，任何时刻只处于一个主状态；状态迁移集中在
 *   DevMgr 内发生。框架阶段实现状态定义、查询、自定义键分发（BT 通道切换 /
 *   灯自检 / 立即休眠）；USB/BLE 的实际切换动作在 Main.c 的启动分支里落地，
 *   二期把“运行时切换（热插拔 USB）”也收口到本模块。
 *******************************************************************************/

#ifndef __DEVMGR_H
#define __DEVMGR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    ST_CHG_ONLY = 0,    /* 充电待机（开关 OFF），主控不初始化外设          */
    ST_BLE_ADV,         /* 蓝牙广播中                                      */
    ST_BLE_CONN,        /* 蓝牙已连接                                      */
    ST_USB_PENDING,     /* 已检测到 USB，等主机枚举                        */
    ST_USB,             /* USB 有线模式                                    */
    ST_SLEEP,           /* 深睡（RAM 保持）                                */
    ST_SAFE             /* 安全模式（通用广播 + 默认键图）                 */
} DevState_t;

void       DevMgr_Init(void);
void       DevMgr_Task(void);
DevState_t DevMgr_GetState(void);
void       DevMgr_SetState(DevState_t st);

/* 自定义动作键分发（KC_BT1/2/3、KC_LED_TEST、KC_SLEEP_NOW）。
 * 由 Kbd.c 在解析到自定义键上升沿时调用；OS 切换在 Keymap 内处理。 */
void DevMgr_HandleCustomKey(uint16_t kc);

/* 当前蓝牙通道槽位（0/1/2 → BT1/BT2/BT3） */
uint8_t DevMgr_GetBTSlot(void);

#ifdef __cplusplus
}
#endif

#endif /* __DEVMGR_H */
