/********************************** (C) COPYRIGHT *******************************
 * File Name          : Main.c
 * Description        : 4.2 键盘 —— 固件入口与初始化流程
 *
 *   初始化顺序（与说明书 3.1 分层 + 4.6 上电判定对应）：
 *     时钟 → 调试串口 → Flash/ADC → 键图 → 键盘扫描(GPIO+TMR0) → 模块识别
 *     → 滑阻/指示灯 → 状态机 → 睡眠 → USB/BLE 二选一 → 主循环
 *
 *   USB/BLE 仲裁（4.6）：先调 UsbHid_Init() 探测是否有真主机枚举；
 *     成功 → USB 有线模式（USB 优先）；失败（只是充电头）→ 退回 BLE。
 *   BLE 分支：CH58X_BLEInit → HAL_Init → BleKbd_Init → 循环 BleKbd_Process()。
 *   USB  分支：循环 KB_Task + Vial_Task + 周期任务，1ms 一圈。
 *******************************************************************************/

#include "CH58x_common.h"

#include "BoardConfig.h"
#include "Board.h"
#include "Kbd.h"
#include "Keymap.h"
#include "Adc.h"
#include "Module.h"
#include "Slider.h"
#include "Led.h"
#include "DevMgr.h"
#include "Sleep.h"
#include "Flash.h"
#include "AppConfig.h"
#include "Consumer.h"
#include "UsbHid.h"
#include "Vial.h"

#if KB_BLE_ENABLE
#include "CONFIG.h"
#include "HAL.h"
#include "BleKbd.h"
/* BLE 协议栈 RAM 堆（大小见 BLE_HID/HAL/include/config.h） */
__attribute__((aligned(4))) uint32_t MEM_BUF[BLE_MEMHEAP_SIZE / 4];
#endif

#define BOOT_MODE_USB   0
#define BOOT_MODE_BLE   1

/* 滑阻步进回调：把“拨动一格”翻译成消费类音量键 */
static void on_slider_step(int8_t dir)
{
    uint16_t usage = (dir > 0) ? CONSUMER_USAGE_VOL_UP : CONSUMER_USAGE_VOL_DN;
    if (KB_ConsumerSend != 0)
    {
        KB_ConsumerSend(usage);
    }
}

/* 上电模式判定：USB 主机优先，否则蓝牙 */
static uint8_t ModeSelect(void)
{
#if !KB_BLE_ENABLE
    UsbHid_Init();
    Board_Log("mode: usb only\r\n");
    return BOOT_MODE_USB;
#elif !KB_BLE_AUTO
    UsbHid_Init();
    Board_Log("mode: usb forced\r\n");
    return BOOT_MODE_USB;
#else
    if (UsbHid_Init())
    {
        Board_Log("mode: usb\r\n");
        return BOOT_MODE_USB;
    }
    /* 没有 USB 主机：释放 USB 口，改走蓝牙 */
    UsbHid_Exit();
    Board_Log("mode: ble\r\n");
    return BOOT_MODE_BLE;
#endif
}

/* 电池电压 → 百分比（说明 4.9 / 报告 3.1）：
 * 低于 BAT_NO_BAT_MV 判"无电池"，空/满电压线性映射。 */
static uint8_t battery_pct(uint16_t mv)
{
    if (mv < BAT_NO_BAT_MV || mv <= BAT_EMPTY_MV)
    {
        return 0;
    }
    if (mv >= BAT_FULL_MV)
    {
        return 100;
    }
    return (uint8_t)(((uint32_t)(mv - BAT_EMPTY_MV) * 100u) /
                     (BAT_FULL_MV - BAT_EMPTY_MV));
}

/* 电量 1Hz 采样 + 分档 + 低电告警（报告 3.1 / 4.3-3）。
 * Adc_ReadBatteryMv() 已含 ×3/2 分压还原（说明 C11）。 */
static void battery_task(void)
{
    static uint8_t  s_first = 1;
    static uint32_t s_bat_tick;
    static uint32_t s_alarm_tick;
    uint16_t mv;
    uint8_t  pct;

    if (!s_first && (uint32_t)(KB_Tick - s_bat_tick) < ADC_BAT_PERIOD_MS)
    {
        return;
    }
    s_first    = 0;
    s_bat_tick = KB_Tick;

    mv  = Adc_ReadBatteryMv();
    pct = battery_pct(mv);

    if (pct < BAT_LOW_ALARM_PCT)
    {
        /* 低电/无电池：慢闪告警，不覆盖电量灯的闪烁相位 */
        if ((uint32_t)(KB_Tick - s_alarm_tick) >= 5000u)
        {
            s_alarm_tick = KB_Tick;
            Led_Blink(2);
        }
    }
    else
    {
        Led_ShowBattery(pct);
    }
}

/* 周期任务：模块识别 / 滑阻 / 灯 / 状态机 / 睡眠 / 电量。
 * 这些任务内部各自按 KB_Tick 控制周期，这里每圈调用即可。 */
static void periodic_tasks(void)
{
    Config_Task();      /* A2: 100ms 延迟落盘 */
    Module_Task();
    Slider_Task();
    Led_Task();
    DevMgr_Task();
    Sleep_Task();
    battery_task();
}

int main(void)
{
    uint8_t boot_mode;

    /* 1. 系统时钟 60MHz */
    SetSysClock(CLK_SOURCE_PLL_60MHz);

    /* 2. 调试串口（PB12/PB13，115200） */
    Board_DebugInit();
    Board_Log("\r\n=== " FW_NAME " " FW_VERSION_STR " ===\r\n");

    /* 3. 持久化 / 模拟采样 */
    Flash_Init();
    Config_Init();      /* A2: 读回 os_mode / bt_slot / 去抖参数 */
    Adc_Init();

    /* 4. 键图 + 键盘扫描（GPIO + 1ms TMR0） */
    Keymap_Init();
    Vial_Init();
    KeyboardInit();

    /* 5. 模块识别 / 滑阻 / 灯 / 状态机 / 睡眠 */
    Module_Init();
    Slider_Init();
    Led_Init();
    DevMgr_Init();
    Sleep_Init();
    Slider_SetStepCallback(on_slider_step);

    /* 6. 上电显示实测电量（1Hz 采样链路接线，替代原写死 100 的占位） */
    (void)Adc_ReadBatteryMv();          /* 首次读数预热 ADC 通道 */
    battery_task();

    /* 7. USB / BLE 二选一 */
    boot_mode = ModeSelect();

#if KB_BLE_ENABLE
    if (boot_mode == BOOT_MODE_BLE)
    {
        CH58X_BLEInit();        /* BLE 库：堆 / MAC / 射频回调 */
        HAL_Init();             /* RTC 625us 时基 */
        BleKbd_Init();          /* GAP/GATT/HID + 广播 */
        DevMgr_SetState(ST_BLE_ADV);

        while (1)
        {
            BleKbd_Process();   /* TMOS 调度 + 内部会驱动 KB_Task */
            periodic_tasks();
        }
    }
#endif

    /* USB 有线模式 */
    DevMgr_SetState(ST_USB);
    while (1)
    {
        KB_Task();
        Vial_Task();
        periodic_tasks();
        mDelaymS(1);
    }
}

/******************************** endfile @ Main ******************************/
