/********************************** (C) COPYRIGHT *******************************
 * File Name          : Kbd.c
 * Description        : 4.2 键盘 —— 矩阵扫描 / 去抖 / 事件队列 / 报表编排
 *
 *   信号流（与说明书 4.1 对齐）：
 *     1ms TMR0 中断 → Matrix_Scan()：行扫列读 → Debounce_Update() 去抖
 *        → 稳定态变化时写入事件队列（与上报解耦）
 *     主循环 → KB_Task()：消费事件（TG/TO/DF/自定义）→ 每帧从“当前按下的
 *        MO 键”重建瞬时层 → 从稳定态重建 HID 键列表 → Hid_Build6KRO/NKRO
 *        → 变化才发送（1k 上报由“变化才发帧”实现，不额外造节拍）
 *
 *   设计要点：
 *     - 扫描固定 1ms、5ms 扫完一轮；按下 5ms / 抬起 10ms 去抖。
 *     - 层键（MO）用“每帧全量重建”而非增量维护，按下/抬起天然同步，不会漏。
 *     - TG/TO/DF 与自定义动作键用事件边沿触发，避免重复执行。
 *     - 主循环单趟遍历同时完成 MO 重建与按下坐标收集，报表解析只针对
 *       按下的键（空闲时每帧格访问 190 -> 95），不改变防卡层语义。
 *     - 本文件对外只暴露 Kbd.h 的 KB_* 接口，传输层无需了解内部结构。
 *******************************************************************************/

#include <string.h>

#include "Kbd.h"
#include "Debounce.h"
#include "Keymap.h"
#include "Hid.h"
#include "Consumer.h"
#include "Board.h"
#include "DevMgr.h"
#include "Module.h"
#include "AppConfig.h"

/* ================================================================== *
 *  共享全局（Kbd.h 中 extern）
 * ================================================================== */
uint8_t           KB_Report[KB_REPORT_SIZE];
uint8_t           KB_ReportSent[KB_REPORT_SIZE];
uint8_t           KB_LED_State;
volatile uint8_t  KB_Ble_Connected;
volatile uint32_t KB_Tick;

volatile uint32_t KB_RawMap[MATRIX_ROWS];
volatile uint8_t  KB_RawDumpFlag;
volatile uint8_t  KB_RawPinA;
volatile uint8_t  KB_RawPinB;
volatile uint8_t  KB_EventFlag;
volatile uint8_t  KB_EventRow;
volatile uint8_t  KB_EventCol;
volatile uint8_t  KB_EventDown;

uint8_t (*KB_ConsumerSend)(uint16_t usage) = 0;

/* ================================================================== *
 *  内部状态
 * ================================================================== */
static DebounceKey_t s_deb[MATRIX_ROWS][MATRIX_COLS];   /* 每键去抖状态   */
static uint8_t       s_stable[MATRIX_ROWS][MATRIX_COLS];/* 去抖后按下态   */
static uint8_t       s_scan_row;                        /* 当前扫描行     */
static uint8_t     (*s_send_func)(uint8_t *report) = 0; /* 6KRO 发送函数  */
static uint32_t      s_last_send_tick;                  /* 上次发送时刻   */
static uint16_t      s_last_consumer;                   /* 上次消费类 usage */
/* 从配置区读回的去抖参数（报告 1.4-3：持久化参数需生效）。
 * ISR 只读这两个静态值，不在中断里调用 Flash/配置层。 */
static uint8_t       s_deb_down_ms = DEBOUNCE_DOWN_MS;
static uint8_t       s_deb_up_ms   = DEBOUNCE_UP_MS;

/* 事件队列：中断里单生产者入队，主循环单消费者出队 */
typedef struct
{
    uint8_t row;
    uint8_t col;
    uint8_t down;
} KeyEvt_t;

#define EVT_Q_SIZE   16
static volatile KeyEvt_t s_evt[EVT_Q_SIZE];
static volatile uint8_t  s_evt_head;    /* 写入位置 */
static volatile uint8_t  s_evt_tail;    /* 读出位置 */

/* 事件入队（中断内调用） */
static void evt_push(uint8_t row, uint8_t col, uint8_t down)
{
    uint8_t next = (uint8_t)((s_evt_head + 1u) % EVT_Q_SIZE);
    if (next != s_evt_tail)             /* 队列未满才写，满则丢弃最旧语义 */
    {
        s_evt[s_evt_head].row  = row;
        s_evt[s_evt_head].col  = col;
        s_evt[s_evt_head].down = down;
        s_evt_head = next;
    }
}

/* ================================================================== *
 *  1ms 扫描（TMR0 中断内调用）
 * ================================================================== */
void Matrix_Scan(void)
{
    uint32_t cols;
    uint8_t  c;

    /* 选中当前行、等待电平稳定、读全部列 */
    Board_DriveRowLow(s_scan_row);
    Board_DelayUs(ROW_SETTLE_US);
    cols = Board_ReadCols();

    /* 原始态：列为低 = 按下。存原始位图供产测/调试 */
    KB_RawMap[s_scan_row] = (~cols) & ((1u << MATRIX_COLS) - 1u);

    for (c = 0; c < MATRIX_COLS; c++)
    {
        uint8_t raw = (cols & (1u << c)) ? 0u : 1u;   /* 低=按下 */
        uint8_t st;

        if (Debounce_Update(&s_deb[s_scan_row][c], raw, KB_Tick,
                            s_deb_down_ms, s_deb_up_ms, &st))
        {
            /* 稳定态变化：更新并产生一个事件 */
            s_stable[s_scan_row][c] = st;
            evt_push(s_scan_row, c, st);

            /* 兼容旧接口：记录最近一次变化（调试/产测用） */
            KB_EventFlag = 1;
            KB_EventRow  = s_scan_row;
            KB_EventCol  = c;
            KB_EventDown = st;
        }
    }

    /* 行轮转，5ms 扫完一轮 */
    s_scan_row = (uint8_t)((s_scan_row + 1u) % MATRIX_ROWS);
}

/* ================================================================== *
 *  收集当前生效的 HID 键码（普通键 + 修饰键），并单独取一个消费类键
 *  rows/cols 非 NULL 时只解析给定的按下坐标列表（KB_Task 热路径）；
 *  为 NULL 时全矩阵遍历（KB_ReportBuild / KB_NKRO_ReportBuild 冷路径）。
 *  两条路径共用同一份键码过滤逻辑，避免语义分叉。
 *  返回收集到的键数（写入 keys[]），*consumer 输出消费类 usage（0=无）
 * ================================================================== */
static uint8_t collect_keys(const uint8_t *rows, const uint8_t *cols, uint8_t np,
                            uint16_t *keys, uint8_t max, uint16_t *consumer)
{
    uint8_t  i, r, c, n = 0;
    uint8_t  total = (rows == 0) ? (uint8_t)(MATRIX_ROWS * MATRIX_COLS) : np;
    uint16_t cons = 0;

    for (i = 0; i < total; i++)
    {
        uint16_t kc;

        if (rows == 0)
        {
            r = (uint8_t)(i / MATRIX_COLS);
            c = (uint8_t)(i % MATRIX_COLS);
            if (!s_stable[r][c])
            {
                continue;
            }
        }
        else
        {
            r = rows[i];
            c = cols[i];
        }

        kc = Keymap_GetActiveKeycode(r, c);
        if (kc == KC_NO || kc == KC_TRNS)
        {
            continue;
        }
        /* 层键 / 自定义键不进 HID 报表 */
        if (KC_IS_MO(kc) || KC_IS_TG(kc) || KC_IS_TO(kc) || KC_IS_DF(kc) ||
            KC_IS_CUSTOM(kc))
        {
            continue;
        }
        /* 消费类键单独走 consumer 通道，取第一个有效项 */
        if (KC_IS_CONSUMER(kc))
        {
            if (cons == 0)
            {
                cons = Consumer_KeycodeToUsage(kc);
            }
            continue;
        }
        /* 普通键 / 修饰键 */
        if (n < max)
        {
            keys[n++] = kc;
        }
    }

    if (consumer != 0)
    {
        *consumer = cons;
    }
    return n;
}

/* 构建 6KRO 报表到 KB_Report */
void KB_ReportBuild(uint8_t *report)
{
    uint16_t keys[32];
    uint8_t  n;
    uint16_t cons;

    n = collect_keys(0, 0, 0, keys, (uint8_t)(sizeof(keys) / sizeof(keys[0])), &cons);
    Hid_Build6KRO(keys, n, Keymap_GetOSMode(), report);
}

void KB_NKRO_ReportBuild(uint8_t *report)
{
    uint16_t keys[32];
    uint8_t  n;
    uint16_t cons;

    n = collect_keys(0, 0, 0, keys, (uint8_t)(sizeof(keys) / sizeof(keys[0])), &cons);
    Hid_BuildNKRO(keys, n, Keymap_GetOSMode(), report);
}

/* ================================================================== *
 *  发送（变化才发 / 100ms 保活重发）
 * ================================================================== */
static void send_if_changed(void)
{
    uint8_t changed = 0;
    uint8_t i;

    if (s_send_func == 0)
    {
        return;
    }

    for (i = 0; i < KB_REPORT_SIZE; i++)
    {
        if (KB_Report[i] != KB_ReportSent[i])
        {
            changed = 1;
            break;
        }
    }

    if (changed || (uint32_t)(KB_Tick - s_last_send_tick) >= KB_REFRESH_TICKS)
    {
        if (KB_Send(KB_Report))
        {
            memcpy(KB_ReportSent, KB_Report, KB_REPORT_SIZE);
            s_last_send_tick = KB_Tick;
        }
    }
}

/* ================================================================== *
 *  主循环任务
 * ================================================================== */
void KB_Task(void)
{
    uint8_t  r, c;
    uint8_t  mobits = 0;
    uint16_t keys[32];
    uint8_t  pressed_r[32];    /* 本帧按下的坐标缓存，与 keys[] 同深 */
    uint8_t  pressed_c[32];
    uint8_t  np = 0;
    uint8_t  n;
    uint16_t cons = 0;

    /* ---------- 1. 消费事件：层切换 / 自定义动作（边沿触发） ---------- */
    while (s_evt_tail != s_evt_head)
    {
        uint8_t  row = s_evt[s_evt_tail].row;
        uint8_t  col = s_evt[s_evt_tail].col;
        uint8_t  down = s_evt[s_evt_tail].down;
        uint16_t kc;

        s_evt_tail = (uint8_t)((s_evt_tail + 1u) % EVT_Q_SIZE);

        /* 层键与自定义键都以“base 层”解析，避免与当前瞬时层互相依赖 */
        kc = Keymap_GetKeycode(Keymap_GetBaseLayer(), row, col);

        if (KC_IS_TG(kc) || KC_IS_TO(kc) || KC_IS_DF(kc))
        {
            Keymap_ApplyLayerKey(kc, down);
        }
        else if (KC_IS_CUSTOM(kc) && down)
        {
            /* OS 切换在 Keymap 内处理；BT/灯/休眠交给 DevMgr */
            if (!Keymap_ProcessCustom(kc, down))
            {
                DevMgr_HandleCustomKey(kc);
            }
        }
        /* MO 不在这里处理，交给下面全量重建 */
    }

    /* ---------- 2. 单趟遍历：重建瞬时层(MO) + 收集按下坐标 ----------
     * 仍是“每帧从当前按住的 MO 键全量重建”，防卡层的性质不变；
     * 顺带把按下坐标记下来，第 3 步就不必再全矩阵扫一遍。 */
    for (r = 0; r < MATRIX_ROWS; r++)
    {
        for (c = 0; c < MATRIX_COLS; c++)
        {
            uint16_t kc;

            if (!s_stable[r][c])
            {
                continue;
            }

            kc = Keymap_GetKeycode(Keymap_GetBaseLayer(), r, c);
            if (KC_IS_MO(kc))
            {
                mobits |= (uint8_t)(1u << (kc & QK_LAYER_MASK));
            }
            if (np < (uint8_t)(sizeof(pressed_r) / sizeof(pressed_r[0])))
            {
                pressed_r[np] = r;
                pressed_c[np] = c;
                np++;
            }
        }
    }
    Keymap_SetMomentaryMask(mobits);

    /* ---------- 3. 只对按下的键做层解析与报表打包 ---------- */
    n = collect_keys(pressed_r, pressed_c, np, keys,
                     (uint8_t)(sizeof(keys) / sizeof(keys[0])), &cons);
    Hid_Build6KRO(keys, n, Keymap_GetOSMode(), KB_Report);

    /* ---------- 4. 变化则上报 ----------
     * 换图锁期间只记账不转发（MODULE_SWAP_LOCK_MS，说明 3.4 / 报告 1.2）：
     * 事件已消费、报表已构建，但不向主机发送，避免半插状态产生误触。 */
    if (!Module_IsSwapLocked())
    {
        send_if_changed();

        /* ---------- 5. 消费类通道（音量/静音/媒体） ---------- */
        if (cons != s_last_consumer)
        {
            if (KB_ConsumerSend != 0)
            {
                KB_ConsumerSend(cons);
            }
            s_last_consumer = cons;
        }
    }
}

/* ================================================================== *
 *  对外接口
 * ================================================================== */
void KB_SetSendFunc(uint8_t (*fn)(uint8_t *report))
{
    s_send_func = fn;
}

void KB_SetConsumerSendFunc(uint8_t (*fn)(uint16_t usage))
{
    KB_ConsumerSend = fn;
}

uint8_t KB_Send(uint8_t *report)
{
    if (s_send_func == 0 || report == 0)
    {
        return 0;
    }
    return s_send_func(report);
}

void KB_SetLEDState(uint8_t state)
{
    KB_LED_State = state;
}

void KB_ResetReport(void)
{
    uint8_t r, c;

    memset(KB_Report, 0, KB_REPORT_SIZE);
    memset(KB_ReportSent, 0, KB_REPORT_SIZE);
    memset((void *)s_stable, 0, sizeof(s_stable));
    for (r = 0; r < MATRIX_ROWS; r++)
    {
        for (c = 0; c < MATRIX_COLS; c++)
        {
            Debounce_Init(&s_deb[r][c]);
        }
    }
}

uint8_t KB_KeyPressed(uint8_t row, uint8_t col)
{
    if (row >= MATRIX_ROWS || col >= MATRIX_COLS)
    {
        return 0;
    }
    return s_stable[row][col];
}

/* ================================================================== *
 *  初始化：GPIO + 1ms 扫描定时器
 * ================================================================== */
void KeyboardInit(void)
{
    uint8_t r, c;

    /* 矩阵 GPIO */
    Board_MatrixInit();

    /* 读回持久化的去抖参数（Config_Init 已在本函数之前完成） */
    s_deb_down_ms = Config_GetDebounceDown();
    s_deb_up_ms   = Config_GetDebounceUp();
    if (s_deb_down_ms == 0) { s_deb_down_ms = DEBOUNCE_DOWN_MS; }
    if (s_deb_up_ms   == 0) { s_deb_up_ms   = DEBOUNCE_UP_MS;   }

    /* 去抖表 / 稳定态 清零 */
    for (r = 0; r < MATRIX_ROWS; r++)
    {
        for (c = 0; c < MATRIX_COLS; c++)
        {
            Debounce_Init(&s_deb[r][c]);
            s_stable[r][c] = 0;
        }
    }
    s_scan_row       = 0;
    s_evt_head       = 0;
    s_evt_tail       = 0;
    KB_Tick          = 0;
    s_last_send_tick = 0;
    s_last_consumer  = 0;
    memset(KB_Report, 0, KB_REPORT_SIZE);
    memset(KB_ReportSent, 0, KB_REPORT_SIZE);

    /* TMR0 配 1ms 周期中断：TMR0_TimerInit 的计数单位为系统时钟 */
    TMR0_TimerInit(FREQ_SYS / 1000U);
    TMR0_ITCfg(ENABLE, TMR0_3_IT_CYC_END);
    PFIC_SetPriority(TMR0_IRQn, 0xF0);   /* 较高优先级，保证扫描节拍 */
    PFIC_EnableIRQ(TMR0_IRQn);
}

/* ================================================================== *
 *  TMR0 中断：1ms 节拍 + 扫一行
 * ================================================================== */
void TMR0_IRQHandler(void)
{
    if (TMR0_GetITFlag(TMR0_3_IT_CYC_END))
    {
        TMR0_ClearITFlag(TMR0_3_IT_CYC_END);
        KB_Tick++;
        Matrix_Scan();
    }
}
