/********************************** (C) COPYRIGHT *******************************
 * File Name          : AppConfig.h
 * Description        : 4.2 键盘 —— 全局配置区（A2 / E1 接线模块）
 *
 *   把散落在各模块 RAM 里的持久化状态收口到一份结构体：
 *     os_mode（Win/Mac）、当前 BT slot、去抖参数。
 *   底层复用 Flash.c 的 A/B 双页乒乓 + CRC16，写入延迟 100ms 合并
 *   （BLE 短连接间隔下写 flash 易断连，见说明书第五章）。
 *******************************************************************************/
#ifndef __APPCONFIG_H
#define __APPCONFIG_H

#include <stdint.h>

/* 配置区版本：结构体变更必须 +1，版本不匹配直接载默认并重写 */
#define CFG_STORE_VERSION       1

typedef struct
{
    uint8_t  os_mode;           /* 0=Win, 1=Mac                        */
    uint8_t  bt_slot;           /* 0=BT1, 1=BT2, 2=BT3                */
    uint8_t  debounce_down_ms;  /* 按下去抖，产测可调                  */
    uint8_t  debounce_up_ms;    /* 抬起去抖，吸收磁吸触点瞬断          */
    uint8_t  reserved[4];       /* 对齐 / 后续扩展，保持 8 字节        */
} Config_t;

/* 上电：读配置区，失败或版本不匹配则载默认并标记待写 */
void     Config_Init(void);
/* 周期任务：处理延迟落盘，主循环每圈调用 */
void     Config_Task(void);

/* 读写（改动会自动标记 dirty，100ms 后合并落盘） */
uint8_t  Config_GetOSMode(void);
void     Config_SetOSMode(uint8_t mac);
uint8_t  Config_GetBTSlot(void);
void     Config_SetBTSlot(uint8_t slot);
uint8_t  Config_GetDebounceDown(void);
uint8_t  Config_GetDebounceUp(void);

/* 立即落盘（进入休眠前 / 掉电前调用） */
void     Config_Flush(void);

#endif /* __APPCONFIG_H */
