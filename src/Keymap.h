/********************************** (C) COPYRIGHT *******************************
 * File Name          : Keymap.h
 * Description        : 4.2 键盘 —— 键图 / 层管理 / 布局槽位
 *
 *   职责（对应说明书 3.1 应用层 Keymap.c、4.2 布局槽位、4.3 四层与 FN）：
 *     - 保存 4 层键图：0=base，1=Fn，2=符号，3=功能
 *     - FN 瞬时层压栈/弹栈（不做层锁），透明键 KC_TRNS 向下穿透
 *     - 布局槽位 A/B：左 F 右 PAD / 左 PAD 右 F 的物理互换，
 *       互换时左右延伸列的键值对调（键位跟随模块走）
 *     - Win/Mac 模式标志（重映射在 Hid.c 报表构建处统一做）
 *     - 自定义动作键（OS 切换 / BT 通道 / 灯 / 休眠）的拦截
 *
 *   层栈规则（4.3）：active layer = 最高置位的瞬时层；无瞬时层则用 base。
 *   解析顺序：从 active 层向 0 层查找，遇 KC_TRNS 继续下层，遇 KC_NO 终止。
 *******************************************************************************/

#ifndef __KEYMAP_H
#define __KEYMAP_H

#include <stdint.h>
#include "BoardConfig.h"
#include "Keycodes.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LAYER_BASE      0   /* LAYER_A_BASE / LAYER_B_BASE                     */
#define LAYER_FN        1   /* LAYER_A_FN   / LAYER_B_FN                       */
#define LAYER_SYMBOL    2   /* 符号层                                          */
#define LAYER_FUNC      3   /* 功能层（BT1/BT2/BT3、OS 切换等）                */
#define LAYER_COUNT     4

/* 初始化：加载默认键图、生成槽位 B、清层栈。 */
void Keymap_Init(void);

/* 重新生成指定槽位的默认键图（存储失效 / 换槽位 / VIA 恢复默认时回退）。 */
void Keymap_LoadDefaults(uint8_t slot);

/* 重置所有层状态（换图/唤醒后调用，FN 强制释放）。 */
void Keymap_ResetLayers(void);

/* 直接取某层某坐标的键码（不穿透）。 */
uint16_t Keymap_GetKeycode(uint8_t layer, uint8_t row, uint8_t col);

/* 取当前生效键码（按 active 层向下穿透 KC_TRNS）。 */
uint16_t Keymap_GetActiveKeycode(uint8_t row, uint8_t col);

/* 处理一次按键事件对“层状态”的影响：
 *   - MO(layer) 按下置位瞬时层、抬起清位
 *   - TG/TO/DF 切换 base 层
 * 返回 1 表示这是一枚“层键”，不应作为普通键上报 HID。 */
uint8_t Keymap_ApplyLayerKey(uint16_t kc, uint8_t down);

/* 处理自定义动作键（OS/BT/灯/休眠）。返回 1=已消费（不进 HID）。 */
uint8_t Keymap_ProcessCustom(uint16_t kc, uint8_t down);

/* 直接设置瞬时层位图（Kbd.c 每帧根据当前按下的 MO 键重建，天然同步按下/抬起）。 */
void Keymap_SetMomentaryMask(uint8_t mask);

/* 当前 active 层号（最高瞬时层，否则 base）。 */
uint8_t Keymap_GetActiveLayer(void);

/* base 层号。 */
uint8_t Keymap_GetBaseLayer(void);

/* 布局槽位 A/B。 */
uint8_t Keymap_GetLayoutSlot(void);
void    Keymap_SetLayoutSlot(uint8_t slot);

/* Win/Mac 模式（0=win，1=mac）。 */
uint8_t Keymap_GetOSMode(void);
void    Keymap_SetOSMode(uint8_t mac);
void    Keymap_ToggleOSMode(void);

/* ---- A3 Vial 桥接 -------------------------------------------------- *
 * Vial.c 的键图镜像指向这里，VIA 改键直接落到报表路径，不再有两份真相源。
 * 返回当前布局槽位那份 4 层 × ROW_TOTAL × COL_TOTAL 连续数组的首元素地址。
 * 槽位切换会调 Vial_ReloadForSlot() 重新指向并载入该槽位的存储。        */
uint16_t *Keymap_GetVialBuffer(void);

#ifdef __cplusplus
}
#endif

#endif /* __KEYMAP_H */
