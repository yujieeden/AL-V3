/********************************** (C) COPYRIGHT *******************************
 * File Name          : DevMgr.c
 * Description        : 全局状态机与自定义键分发
 *******************************************************************************/

#include "DevMgr.h"
#include "BoardConfig.h"
#include "Keycodes.h"
#include "Led.h"
#include "Sleep.h"
#include "Board.h"
#include "Kbd.h"
#include "Module.h"
#include "Slider.h"
#include "AppConfig.h"

static DevState_t s_state;
static uint8_t    s_bt_slot;    /* 0=BT1, 1=BT2, 2=BT3 */
static uint8_t    s_conflict_seen;
static uint32_t   s_adv_tick;   /* 进入广播态的时刻，用于回连超时判定 */

void DevMgr_Init(void)
{
    s_state         = ST_BLE_ADV;     /* 上电默认先按蓝牙广播（USB 分支由 Main 决定） */
    s_bt_slot       = Config_GetBTSlot();  /* 报告 1.4-3：读回持久化的 BT 通道 */
    s_conflict_seen = 0;
    s_adv_tick      = KB_Tick;
}

void DevMgr_Task(void)
{
    /* 状态机运行时迁移（报告 3.1/3.2）：
     * 1) BLE 连接/断开 → ST_BLE_CONN / ST_BLE_ADV
     * 2) 广播态超过 BT_RECONNECT_TIMEOUT_MS 未连上 → ST_SAFE
     * 3) 模块识别冲突 → 灯提示（Module_HasConflict 接线）
     * 4) 滑阻在位 → 视为活跃，刷新休眠计时（Slider_IsPresent 接线）
     * USB 热插拔运行时切换与看门狗超时仍属遗留，见交付说明。 */
    if (s_state == ST_BLE_CONN && !KB_Ble_Connected)
    {
        DevMgr_SetState(ST_BLE_ADV);
    }
    else if (s_state == ST_BLE_ADV && KB_Ble_Connected)
    {
        DevMgr_SetState(ST_BLE_CONN);
    }

    if (s_state == ST_BLE_ADV &&
        (uint32_t)(KB_Tick - s_adv_tick) >= BT_RECONNECT_TIMEOUT_MS)
    {
        DevMgr_SetState(ST_SAFE);
    }

    if (Module_HasConflict())
    {
        if (!s_conflict_seen)
        {
            s_conflict_seen = 1;
            Led_Blink(5);       /* 模块异常：快闪提示（说明 4.2） */
            Board_Log("module: conflict\r\n");
        }
    }
    else
    {
        s_conflict_seen = 0;
    }

    if (Slider_IsPresent())
    {
        Sleep_NotifyActivity();
    }
}

DevState_t DevMgr_GetState(void)
{
    return s_state;
}

void DevMgr_SetState(DevState_t st)
{
    if (st == s_state)
    {
        return;
    }
    s_state = st;
    if (st == ST_BLE_ADV)
    {
        s_adv_tick = KB_Tick;   /* 重新起算回连超时 */
    }

    /* 状态迁移的副作用集中在这里 */
    switch (st)
    {
        case ST_SLEEP:
            Board_Log("state: SLEEP\r\n");
            break;
        case ST_SAFE:
            Board_Log("state: SAFE\r\n");
            Led_Blink(5);
            break;
        case ST_USB:
            Board_Log("state: USB\r\n");
            break;
        case ST_BLE_ADV:
            Board_Log("state: BLE_ADV\r\n");
            break;
        case ST_BLE_CONN:
            Board_Log("state: BLE_CONN\r\n");
            break;
        default:
            break;
    }
}

void DevMgr_HandleCustomKey(uint16_t kc)
{
    switch (kc)
    {
        case KC_BT1:
            s_bt_slot = 0;
            Config_SetBTSlot(s_bt_slot);
            Led_Blink(1);       /* 最左 1 颗闪 1 次（图案见 4.9） */
            Board_Log("custom: BT1\r\n");
            /* 真正切通道：二期调用 BleKbd 的定向回连接口（报告 3.1 遗留） */
            break;

        case KC_BT2:
            s_bt_slot = 1;
            Config_SetBTSlot(s_bt_slot);
            Led_Blink(2);       /* 最左 1 颗闪 2 次 */
            Board_Log("custom: BT2\r\n");
            break;

        case KC_BT3:
            s_bt_slot = 2;
            Config_SetBTSlot(s_bt_slot);
            Led_Blink(3);
            Board_Log("custom: BT3\r\n");
            break;

        case KC_LED_TEST:
            Led_Blink(1);
            Board_Log("custom: LED_TEST\r\n");
            break;

        case KC_SLEEP_NOW:
            Board_Log("custom: SLEEP_NOW\r\n");
            Sleep_Enter();
            break;

        default:
            break;
    }
}

uint8_t DevMgr_GetBTSlot(void)
{
    return s_bt_slot;
}
