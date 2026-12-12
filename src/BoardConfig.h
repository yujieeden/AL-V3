/********************************** (C) COPYRIGHT *******************************
 * File Name          : BoardConfig.h
 * Description        : 4.2 键盘固件 —— 全板配置中心（Single Source of Truth）
 *
 *   本文件把"硬件相关的一切"集中在一处：主控型号、矩阵尺寸、行/列引脚、
 *   ADC 通道、指示灯引脚、扫描与去抖时序、模块识别阈值、布局槽位、以及
 *   需要硬件冻结后回填的假设项。应用层代码一律只引用本文件的宏，不写死
 *   任何引脚号——硬件改版只改本文件，其余代码不动。
 *
 *   依据：《键盘设计说明 v4.2》第 2 章（硬件架构/引脚）、第 4 章（功能实现）、
 *         附录「固件参数汇总」；《键盘层.docx》第 0~3 层键图；
 *         《原理图信号说明_V1.0.md》第 4 节「建议的 BoardConfig.h 最小改动集」
 *         与《固件审查报告_V1.0.md》1.1/1.4/4.3（引脚层按原理图裁定）。
 *
 *   主控：CH583（QFN48）。CH582/CH583 引脚兼容，参考工程 AL_PAD17 亦按
 *         CH583 构建（config.h 中 CHIP_ID=ID_CH583）。原理图标 CH582M，
 *         二者取舍待 Q1 裁定，本工程暂按 CH583 配置（见假设 [A9]）。
 *
 *   引脚映射已按原理图裁定：本地 15 列 COL1..COL15 + 一组共享模块列
 *   MOD_COL1..MOD_COL4（J2/J3 同名并联），详见第三节。设计说明书 2.8
 *   「固件依赖的硬件冻结清单」中与原理图冲突的假设（[A1]–[A8]）已按
 *   原理图修正；仍待硬件裁定的项集中标注在下方「待确认清单」。
 *******************************************************************************/

#ifndef __BOARD_CONFIG_H
#define __BOARD_CONFIG_H

#include "CH58x_common.h"

/* ================================================================== *
 *  一、固件标识与版本
 * ================================================================== */
#define FW_NAME                 "KB42"
#define FW_VERSION_MAJOR        4
#define FW_VERSION_MINOR        2
#define FW_VERSION_STR          "4.2.0-framework"

/* ================================================================== *
 *  二、矩阵几何（原理图：主板 P2 本地 5×15 + 磁吸共享 4 列）
 *    本地 15 列 COL1..COL15，模块扩展为一组共享的 MOD_COL1..MOD_COL4，
 *    行线两侧共用。总列数 = 15 + 4 = 19。
 *    逻辑列索引：本地 0..14（COL1..COL15），模块 15..18（MOD_COL1..4）。
 * ================================================================== */
#define ROW_TOTAL               5       /* 行数：ROW1..ROW5                */
#define COL_MAIN_TOTAL          15      /* 本地列：COL1..COL15             */
#define COL_MOD_TOTAL           4       /* 共享模块列：MOD_COL1..MOD_COL4  */
#define COL_TOTAL               (COL_MAIN_TOTAL + COL_MOD_TOTAL)            /* =19 */

/* 列区间（逻辑列索引，供键图与扫描使用）：
 *   本地 :  0 .. 14
 *   模块 : 15 .. 18
 * 说明：原理图 J2/J3 同名并联、电气等价（说明 L4/Q7），不存在独立的
 *       「左 4 / 右 4」两组扩展列，故按物理列顺序连续排布。 */
#define COL_INDEX_MAIN_BASE     0
#define COL_INDEX_MOD_BASE      (COL_INDEX_MAIN_BASE + COL_MAIN_TOTAL)       /* =15 */

/* ================================================================== *
 *  三、矩阵引脚
 *    扫描方式：行线轮流输出低电平，列线上拉输入，读列电平判按下。
 *    行线 PB0–PB4（本地与模块共用，见说明 L3 / 清单#10–14）。
 * ================================================================== */
/* --- 行线（GPIOB PB0..PB4）--- */
#define ROW_PORT                GPIOB
#define ROW1_PIN                GPIO_Pin_0
#define ROW2_PIN                GPIO_Pin_1
#define ROW3_PIN                GPIO_Pin_2
#define ROW4_PIN                GPIO_Pin_3
#define ROW5_PIN                GPIO_Pin_4
#define ROW_ALL_PINS            (ROW1_PIN | ROW2_PIN | ROW3_PIN | ROW4_PIN | ROW5_PIN)

/* --- 19 项列线映射（端口 + 引脚）------------------------------------
 * 顺序按物理列 COL1..COL15 + MOD_COL1..MOD_COL4，与逻辑列索引一一对应。
 * 原理图依据：说明 C4/C5/C6、清单#15–33、主板 P1 引脚表。
 * is_b = 1 表示该列在 GPIOB，0 表示在 GPIOA。
 * 用宏表给出初始化列表，Board.c 据此生成唯一的静态映射表。 */
typedef struct
{
    uint8_t  is_b;
    uint32_t pin;
} ColPin_t;

#define COL_PIN_MAP_INIT \
    {0, GPIO_Pin_5},    /*  0  COL1      = PA5         */ \
    {0, GPIO_Pin_6},    /*  1  COL2      = PA6         */ \
    {0, GPIO_Pin_0},    /*  2  COL3      = PA0         */ \
    {0, GPIO_Pin_1},    /*  3  COL4      = PA1         */ \
    {0, GPIO_Pin_2},    /*  4  COL5      = PA2         */ \
    {0, GPIO_Pin_3},    /*  5  COL6      = PA3         */ \
    {0, GPIO_Pin_15},   /*  6  COL7      = PA15/AIN5   */ \
    {0, GPIO_Pin_14},   /*  7  COL8      = PA14/AIN4   */ \
    {0, GPIO_Pin_13},   /*  8  COL9      = PA13/AIN3   */ \
    {0, GPIO_Pin_12},   /*  9  COL10     = PA12/AIN2   */ \
    {0, GPIO_Pin_11},   /* 10  COL11     = PA11        */ \
    {1, GPIO_Pin_20},   /* 11  COL12     = PB20        */ \
    {1, GPIO_Pin_21},   /* 12  COL13     = PB21        */ \
    {1, GPIO_Pin_22},   /* 13  COL14     = PB22        */ \
    {0, GPIO_Pin_7},    /* 14  COL15     = PA7/AIN11   */ \
    {1, GPIO_Pin_16},   /* 15  MOD_COL1  = PB16        */ \
    {1, GPIO_Pin_17},   /* 16  MOD_COL2  = PB17        */ \
    {1, GPIO_Pin_8},    /* 17  MOD_COL3  = PB8         */ \
    {1, GPIO_Pin_9}     /* 18  MOD_COL4  = PB9         */

/* 两端口各自需要一次性读/配的列引脚掩码（由 Board.c / Sleep.c 使用） */
#define COL_A_ALL_PINS          (GPIO_Pin_0  | GPIO_Pin_1  | GPIO_Pin_2  | GPIO_Pin_3  | \
                                 GPIO_Pin_5  | GPIO_Pin_6  | GPIO_Pin_7  | \
                                 GPIO_Pin_11 | GPIO_Pin_12 | GPIO_Pin_13 | \
                                 GPIO_Pin_14 | GPIO_Pin_15)
#define COL_B_ALL_PINS          (GPIO_Pin_8  | GPIO_Pin_9  | GPIO_Pin_16 | \
                                 GPIO_Pin_17 | GPIO_Pin_20 | GPIO_Pin_21 | GPIO_Pin_22)

/* ================================================================== *
 *  四、模拟通道（滑阻 / 电量）
 *    CH583 ADC 外部通道与引脚映射（说明 C8/C9、清单#34/#35）：
 *      A_BAT = PA4 / AIN0  / CH_EXTIN_0
 *      A_SL  = PA9 / AIN13 / CH_EXTIN_13
 *    原理图上 V_ID 在主板侧 NC、无左右独立 ID 信号源（说明 C7/Q4），
 *    故不定义左右 ID 通道；模块识别的判据需在 Q4 裁定后补。
 * ================================================================== */
/* --- 滑阻（音量模块）：A_SL，两侧共用一路 --- */
#define ADC_PIN_SLIDER          GPIO_Pin_9                      /* PA9 / AIN13 */
#define ADC_CH_SLIDER           CH_EXTIN_13

/* --- 电池电量：A_BAT，R8 1k / R7 2k 分压 = BAT+ × 2/3 --- */
#define ADC_PIN_BAT             GPIO_Pin_4                      /* PA4 / AIN0  */
#define ADC_CH_BAT              CH_EXTIN_0
#define BAT_DIV_MUL             3       /* 引脚电压 → 电池电压：×3/2       */
#define BAT_DIV_DIV             2

/* 12bit ADC 满量程与参考电压换算（3.3V 参考，4095 满量程）：
 *   1V ≈ 4095 / 3.3 ≈ 1241 counts；说明书示例写"1V≈1000"为近似值。 */
#define ADC_FULL_SCALE          4095
#define ADC_VREF_MV             3300

/* ================================================================== *
 *  五、开关与指示灯
 *    原理图上不存在 MCU 可读的电源三态开关（说明 C12/Q8），PB5 实为 LED1；
 *    故删除 SW_PIN/SW_PORT/SW_ACTIVE_LEVEL，Board_ReadSwitch() 保留接口
 *    但恒返回 0（无对应硬件）。
 * ================================================================== */
/* 电量指示灯：5 颗（说明 C13、清单#47–51），高电平经 NMOS 点亮。
 * LED1..3 = PB5/PB6/PB7，LED4 = PA10，LED5(CapsLk) = PB18，跨两端口。 */
#define LED_NUM                 5
#define BAT_LED_NUM             4       /* 前 4 颗用于电量分档，第 5 颗为 CapsLk */
#define LED1_PIN                GPIO_Pin_5                      /* PB5  */
#define LED2_PIN                GPIO_Pin_6                      /* PB6  */
#define LED3_PIN                GPIO_Pin_7                      /* PB7  */
#define LED4_PIN                GPIO_Pin_10                     /* PA10 */
#define LED5_PIN                GPIO_Pin_18                     /* PB18 */
#define LED_ON_LEVEL            1                               /* 高电平点亮 */

/* 充电状态 STAT = U1-29(PB19)，ETA6002 开漏输出，小板已有 R6 上拉。
 * 低=充电中，高=完成/未充，2Hz 翻转=安全定时器超时（说明 L7/C14）。 */
#define CHG_STAT_PIN            GPIO_Pin_19                     /* PB19 */
#define CHG_STAT_PORT           GPIOB
#define CHG_STAT_TIMEOUT_HZ     2       /* 2Hz 翻转 = 超时态             */

/* ================================================================== *
 *  六、通信接口引脚（仅记录，实际由 USB/BLE 外设接管，应用层不直接操作）
 * ================================================================== */
/* USB : PB10 = UD-, PB11 = UD+（USB 控制器占用）
 * SWD : PB14 = SWDIO, PB15 = SWCLK
 * RST : PB23
 * UART: PB12 = RXD1_, PB13 = TXD1_（产测/日志，115200）
 * 注意：UART 与 SWD 复用 6pin 调试口（2.7）。 */

/* ================================================================== *
 *  七、时序与功能参数（附录「固件参数汇总」）
 * ================================================================== */
#define SCAN_RATE_HZ            1000    /* 矩阵扫描频率 1kHz（1ms 一帧）   */
/* A4: BLE 连接间隔与实际可达上报帧率声明（说明书 R4）
 * BLE 连接间隔单位为 1.25ms；上报受连接间隔约束，不做虚假的 1kHz 声明。 */
#define BLE_MIN_CONN_INTERVAL_UNITS  6       /* 6 x 1.25ms = 7.5ms  */
#define BLE_MAX_CONN_INTERVAL_UNITS  12      /* 12 x 1.25ms = 15ms  */
#define BLE_REPORT_RATE_MAX_HZ       133     /* 7.5ms 间隔对应约 133Hz */
#define BLE_REPORT_RATE_MIN_HZ       67      /* 15ms  间隔对应约 67Hz  */
#define SCAN_PERIOD_US          (1000000 / SCAN_RATE_HZ)   /* =1000us      */
#define ROW_SETTLE_US           50      /* 行驱动后电平稳定等待 50us       */
#define DEBOUNCE_DOWN_MS        5       /* 按下去抖（立即响应）             */
#define DEBOUNCE_UP_MS          10      /* 抬起去抖（吸收磁吸触点抖动）     */

#define ADC_POS_PERIOD_MS       10      /* 模块识别采样周期                */
#define ADC_SLIDER_PERIOD_MS    10      /* 滑阻采样周期（100Hz）           */
#define ADC_BAT_PERIOD_MS       1000    /* 电量采样周期（1Hz）             */

#define IDLE_SLEEP_TIMEOUT_MS   300000  /* 空闲 5 分钟进深睡               */
#define USB_ENUM_TIMEOUT_MS     500     /* USB 枚举超时（待实测）          */
#define BT_RECONNECT_TIMEOUT_MS 5000    /* BLE 回连超时                    */
#define MODULE_SWAP_LOCK_MS     100     /* 换图期间矩阵事件只记账不转发    */
#define FLASH_WRITE_DELAY_MS    100     /* 延迟落盘（连接活跃时不写 flash）*/

/* ================================================================== *
 *  八、模块识别（ADC 窗口判定，4.2 节）
 *    判定用"窗口 + 迟滞"：落入窗口才算识别成功，离开超过 ±HYST 才失效；
 *    连续 5 次（≈50ms）判定一致才确认变化。阈值单位为 ADC counts。
 *    ⚠ V_ID 在主板侧 NC（说明 C7/Q4），当前无左右 ID 信号源；
 *      MODULE_ID_ADC_ENABLE 保留为改板后的启用开关，默认 0（占位实现）。
 *    ⚠ 具体分压阻值「待硬件冻结」，以下为占位默认值，冻结后回填。
 * ================================================================== */
#define MODULE_ID_ADC_ENABLE    0       /* 1=启用窗口判定（需 Q4 改板后）  */
#define MOD_ID_WINDOW_HYST      50      /* 迟滞 ±50 counts                 */
#define MOD_ID_CONFIRM_CNT      5       /* 连续 5 次一致才确认             */

/* F 区模块分压窗口（占位）*/
#define ADC_TH_F_LOW            1800
#define ADC_TH_F_HIGH           2200
/* PAD 模块分压窗口（占位）*/
#define ADC_TH_PAD_LOW          2600
#define ADC_TH_PAD_HIGH         3000
/* 滑阻有效行程窗口：1V–4V（但 VREF=3.3V，上限按满量程处理）≈ 1241–4095 */
#define ADC_TH_SLIDER_LOW       1241
#define ADC_TH_SLIDER_HIGH      4095

/* ================================================================== *
 *  九、滑阻步进参数（4.8 节）
 * ================================================================== */
#define SLIDER_STEP_PCT         5       /* 位移超过 5% 行程发一步           */
#define SLIDER_STEP_COUNTS      ((ADC_FULL_SCALE * SLIDER_STEP_PCT) / 100)
#define SLIDER_HYST_COUNTS      20      /* 滑阻采样迟滞 ±20 counts          */
#define SLIDER_IDLE_RESET_MS    200     /* 静止 200ms 重设基准              */
#define SLIDER_RATE_LIMIT_HZ    20      /* 最快 20 步/秒                    */

/* ================================================================== *
 *  十、电量分档（4.9 节，左闭右开）
 * ================================================================== */
#define BAT_LED1_TH_PCT         25      /* 0–25%   → 1 颗                  */
#define BAT_LED2_TH_PCT         50      /* 25–50%  → 2 颗                  */
#define BAT_LED3_TH_PCT         75      /* 50–75%  → 3 颗                  */
                                        /* 75–100% → 4 颗                  */
#define BAT_LOW_ALARM_PCT       5       /* 低于 5% 慢闪告警                */
#define BAT_FULL_MV             4200    /* 满电电压                        */
#define BAT_EMPTY_MV            3300    /* 空电电压                        */
#define BAT_NO_BAT_MV           500     /* 低于此值判"无电池"（≈0 判据）   */

/* ================================================================== *
 *  十一、布局槽位（左右模块互换，4.2 节）
 *    组合 A：左 F 区 / 右 PAD；组合 B：左 PAD / 右 F 区。
 *    布局槽位只决定"加载哪套键图指针"，不改矩阵尺寸。
 *    ⚠ 原理图 J2/J3 同名并联、无法区分侧别（Q7），双槽位目前保留为
 *      接口/存储版本兼容的占位，待 Q7 裁定后再决定是否保留对调逻辑。
 * ================================================================== */
typedef enum
{
    LAYOUT_SLOT_A = 0,      /* 左 F 区(15键) + 右 PAD                      */
    LAYOUT_SLOT_B = 1,      /* 左 PAD + 右 F 区                            */
    LAYOUT_SLOT_COUNT = 2
} LayoutSlot_t;

/* 模块类型枚举（4.2 节，含滑阻为本文补齐的第四类）*/
typedef enum
{
    MOD_NONE = 0,           /* 未接入                                      */
    MOD_F,                  /* F 区 15 键模块                              */
    MOD_PAD,                /* PAD 模块                                    */
    MOD_SLIDER              /* 音量滑阻模块                                */
} ModuleType_t;

/* 侧别 */
typedef enum
{
    SIDE_LEFT = 0,
    SIDE_RIGHT,
    SIDE_COUNT
} Side_t;

/* ================================================================== *
 *  十二、全局构建开关
 * ================================================================== */
#define KB_BLE_ENABLE           1       /* 1=启用 BLE，0=仅 USB            */
#define KB_BLE_AUTO             1       /* 1=上电自动判定 USB/BLE          */
#define KB_DEBUG_UART           1       /* 1=开启 UART 调试日志            */

/* ================================================================== *
 *  十三、待确认清单（Q1–Q21 中与固件配置直接相关者，裁定后回填）
 * ------------------------------------------------------------------
 *  [A1] 已按原理图修正：列线为 19 项跨端口映射（第三节），ADC 取 PA4/PA9，
 *       不再与列线冲突（原 C10 硬冲突消除）。
 *  [A2] 已删除：左右独立 ID ADC 无信号源（C7/Q4）。
 *  [A3] 已按原理图修正：滑阻 PA9/AIN13、电量 PA4/AIN0、×3/2 换算。
 *  [A4] 已按原理图修正：5 颗灯 PB5/PB6/PB7/PA10/PB18，STAT=PB19；
 *       删除 SW_PIN（C12/Q8）。
 *  [A5] 已按原理图修正：列分组 15 本地 + 4 共享模块列（C2/L4）。
 *  [A9] Q1：原理图标 CH582M、本工程按 CH583（CHIP_ID=ID_CH583），未裁定。
 *  [Q2/Q15] 完整行列—按键对照表未给出：19 项物理列顺序已按 COL1..15 +
 *       MOD_COL1..4 排布，键图坐标与 Vial 定义的键位布局待冻结。
 *  [Q4] V_ID 断链、唯一空闲模拟脚 PA8 未接：模块识别判据未定义。
 *  [Q5/Q21] 滑阻接法/量程、3V3_EXT 带载上限未给：窗口阈值为占位值。
 *  [Q7] J2/J3 同名并联：无法区分侧别，双槽位保留为占位。
 *  [Q14] 内部上拉阻值/二极管 Vf 与 VIL 未实测：ROW_SETTLE_US 充分性未验。
 *  [Q20] 唤醒源与深睡时序未实测：SLEEP_REAL_ENTER 保持 0。
 * ================================================================== */

#endif /* __BOARD_CONFIG_H */
