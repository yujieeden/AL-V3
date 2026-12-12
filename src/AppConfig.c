/********************************** (C) COPYRIGHT *******************************
 * File Name          : AppConfig.c
 * Description        : 全局配置区实现（A2 / E1 接线）
 *******************************************************************************/
#include "AppConfig.h"
#include "Flash.h"
#include "BoardConfig.h"
#include "Kbd.h"
#include <string.h>

static Config_t s_cfg;
static uint8_t  s_dirty;
static uint32_t s_dirty_tick;

static void load_defaults(void)
{
    memset(&s_cfg, 0, sizeof(s_cfg));
    s_cfg.os_mode          = 0;                    /* 默认 Win（4.4）      */
    s_cfg.bt_slot          = 0;                    /* 默认 BT1             */
    s_cfg.debounce_down_ms = (uint8_t)DEBOUNCE_DOWN_MS;
    s_cfg.debounce_up_ms   = (uint8_t)DEBOUNCE_UP_MS;
}

void Config_Init(void)
{
    s_dirty      = 0;
    s_dirty_tick = 0;

    if (Flash_ReadConfig(&s_cfg, sizeof(s_cfg)))
    {
        /* 版本校验由 Flash.c 的 magic/version 完成；这里再守住字段合法性 */
        if (s_cfg.debounce_down_ms == 0 || s_cfg.debounce_up_ms == 0 ||
            s_cfg.bt_slot > 2 || s_cfg.os_mode > 1)
        {
            load_defaults();
            s_dirty      = 1;
            s_dirty_tick = KB_Tick;
        }
        return;
    }

    load_defaults();
    s_dirty      = 1;      /* 首次上电：空闲后写入默认配置 */
    s_dirty_tick = KB_Tick;
}

static void mark_dirty(void)
{
    s_dirty      = 1;
    s_dirty_tick = KB_Tick;
}

void Config_Task(void)
{
    if (!s_dirty)
    {
        return;
    }
    if ((uint32_t)(KB_Tick - s_dirty_tick) < FLASH_WRITE_DELAY_MS)
    {
        return;
    }
    s_dirty = 0;
    Flash_SaveConfig(&s_cfg, sizeof(s_cfg));
}

void Config_Flush(void)
{
    if (s_dirty)
    {
        s_dirty = 0;
        Flash_SaveConfig(&s_cfg, sizeof(s_cfg));
    }
}

uint8_t Config_GetOSMode(void) { return s_cfg.os_mode; }

void Config_SetOSMode(uint8_t mac)
{
    uint8_t v = mac ? 1u : 0u;
    if (s_cfg.os_mode != v)
    {
        s_cfg.os_mode = v;
        mark_dirty();
    }
}

uint8_t Config_GetBTSlot(void) { return s_cfg.bt_slot; }

void Config_SetBTSlot(uint8_t slot)
{
    if (slot <= 2 && s_cfg.bt_slot != slot)
    {
        s_cfg.bt_slot = slot;
        mark_dirty();
    }
}

uint8_t Config_GetDebounceDown(void) { return s_cfg.debounce_down_ms; }
uint8_t Config_GetDebounceUp(void)   { return s_cfg.debounce_up_ms; }
