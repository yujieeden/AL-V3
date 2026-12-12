/********************************** (C) COPYRIGHT *******************************
 * File Name          : Kbd.h
 * Description        : 4.2 键盘 —— 键盘核心对外接口（板级公共头）
 *
 *   本头文件是“核心层 Kbd.c”与“协议层 UsbHid/BleKbd/Vial”之间的契约。
 *   传输层只认这里的 KB_* 符号：
 *     - KB_Report[8] / KB_ReportSent[8]   6KRO 报表缓冲
 *     - KB_REPORT_SIZE / KB_BLE_NKRO_REPORT_SIZE
 *     - KB_LED_State / KB_Ble_Connected / KB_Tick
 *     - KB_SetSendFunc / KB_Send / KB_SetLEDState / KB_ResetReport / KB_Task
 *     - KB_KeyPressed / KB_ReportBuild / KB_NKRO_ReportBuild / Matrix_Scan
 *     - KeyboardInit
 *   只要这里签名不变，UsbHid.c / BleKbd.c / Vial.c 无需任何改动即可复用。
 *
 *   矩阵尺寸 MATRIX_ROWS/MATRIX_COLS 供 Vial.c 的 s_keymap 使用，
 *   必须与本板 5×19 一致。
 *******************************************************************************/

#ifndef __KBD_H
#define __KBD_H

#include "CH58x_common.h"
#include "BoardConfig.h"
#include "Keycodes.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ------------------------------------------------------------------ *
 *  矩阵尺寸（供 Vial.c 复用；4.2 为 5 行 × 19 列）
 * ------------------------------------------------------------------ */
#define MATRIX_ROWS     ROW_TOTAL       /* =5  */
#define MATRIX_COLS     COL_TOTAL       /* =19 */

/* 兼容宏：Vial.c 用此宏选择其内置默认键图与 VialDef.h 分支。
 * 4.2 实际为直连 GPIO 5×19 扫描（非 TCA9535），但为了复用 Vial.c 而不改其
 * 结构，这里置 1。VialDef.h 已按 5×19 重新生成（报告 1.4-2），与
 * vial_linear_get/set() 的 95 格索引一致；Vial.c 内置默认键图仍是 5×14
 * 草案（C 语言部分初始化合法，剩余列为 KC_NO），待 Q2/Q15 配列冻结后
 * 再生成完整默认键图，届时此宏可删除。 */
#ifndef KB_MATRIX_TCA9535
#define KB_MATRIX_TCA9535   1
#endif

/* ------------------------------------------------------------------ *
 *  报表尺寸
 * ------------------------------------------------------------------ */
#define KB_REPORT_SIZE              8   /* 标准 6KRO：修饰键 + 保留 + 6 键  */
#define KB_BLE_NKRO_REPORT_SIZE     14  /* NKRO：8 修饰位 + 96 键位 + 补齐  */
#define KB_CONSUMER_REPORT_SIZE     2   /* 消费类：16bit usage               */
#define KB_REFRESH_TICKS            100 /* 无变化时每 100ms 重发一次（酉）  */

/* 1ms 定时器扫描节拍（与 SCAN_PERIOD_US 对应）*/
#define KB_SCAN_TICKS               1

/* ------------------------------------------------------------------ *
 *  共享状态（由 Kbd.c 定义，传输层读取/注册）
 * ------------------------------------------------------------------ */
extern uint8_t KB_Report[KB_REPORT_SIZE];
extern uint8_t KB_ReportSent[KB_REPORT_SIZE];
extern uint8_t KB_LED_State;                /* bit0=Num bit1=Caps bit2=Scroll */
extern volatile uint8_t KB_Ble_Connected;   /* 1=BLE 已连接                  */
extern volatile uint32_t KB_Tick;           /* 1ms 系统节拍                  */

/* 原始扫描态（调试/产测用）：每行 19 位，uint32 低 19 位有效 */
extern volatile uint32_t KB_RawMap[MATRIX_ROWS];
extern volatile uint8_t KB_RawDumpFlag;
extern volatile uint8_t KB_RawPinA;
extern volatile uint8_t KB_RawPinB;
extern volatile uint8_t KB_EventFlag;       /* 事件队列非空标志（保留兼容）  */
extern volatile uint8_t KB_EventRow;
extern volatile uint8_t KB_EventCol;
extern volatile uint8_t KB_EventDown;

/* 消费类报表发送钩子（二期接入 USB/BLE 的 Consumer 端点后注册）*/
extern uint8_t (*KB_ConsumerSend)(uint16_t usage);

/* ------------------------------------------------------------------ *
 *  接口
 * ------------------------------------------------------------------ */

/* 键盘初始化：GPIO、1ms 扫描定时器、指示灯、去抖表清零。模式确定后调用。 */
void KeyboardInit(void);

/* 注册 6KRO 报表发送函数（USB/BLE 各自注册自己的）。返回 1=已送出。 */
void KB_SetSendFunc(uint8_t (*fn)(uint8_t *report));

/* 注册消费类报表发送函数（可空；空则消费键静默丢弃）。 */
void KB_SetConsumerSendFunc(uint8_t (*fn)(uint16_t usage));

/* 通过已注册通道发一帧 6KRO 报表。返回 1=已送出，0=无通道/忙。 */
uint8_t KB_Send(uint8_t *report);

/* 主循环任务：出事件队列 → 键图解析 → 构建报表 → 发送。传输层每圈调用。 */
void KB_Task(void);

/* 记录主机下发的 LED 状态（USB EP OUT / BLE HID output report）。 */
void KB_SetLEDState(uint8_t state);

/* 清空报表与按下态（切换通道/换图/断开前调用，避免卡键）。 */
void KB_ResetReport(void);

/* 1ms 矩阵扫描（TMR0 中断内调用）：行扫列读 → 去抖 → 事件入队。 */
void Matrix_Scan(void);

/* 查询去抖后的按下态（Vial 开关矩阵查询用）。 */
uint8_t KB_KeyPressed(uint8_t row, uint8_t col);

/* 构建 6KRO 报表（从当前按下态）。 */
void KB_ReportBuild(uint8_t *report);

/* 构建 BLE NKRO 位图报表。 */
void KB_NKRO_ReportBuild(uint8_t *report);

/* 供 DevMgr/Keymap 使用的“当前布局槽位 / 层”查询（实现见 Keymap.c）。 */
uint8_t KB_GetLayoutSlot(void);
uint8_t KB_GetActiveLayer(void);

#ifdef __cplusplus
}
#endif

#endif /* __KBD_H */
