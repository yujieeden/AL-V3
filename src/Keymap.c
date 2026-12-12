/********************************** (C) COPYRIGHT *******************************
 * File Name          : Keymap.c
 * Description        : 4.2 键盘 —— 4 层键图、布局槽位、层栈与解析实现
 *
 *   键图坐标约定（与 BoardConfig.h 的矩阵划分一致，5 行 × 19 列）：
 *      列 0..3   ：左磁吸延伸（组合 A 下为 F 区 / 数字延伸的 4 列）
 *      列 4..14  ：主体 11 列
 *      列 15..18 ：右磁吸延伸（组合 A 下为 PAD / 导航）
 *
 *   键位来源：《键盘层.docx》base / Fn / 符号 / 功能四张配列图，逐键按图片
 *      从左到右的连续物理列填入（r0 的 / - Ent Esc 1..0 依次落在 c0..c17）。
 *      符号层的 ~ ! @ # ... 由 LSFT(kc) 组合输出，Hid.c 拆成左 Shift + 基础键。
 *      布局槽位 B 由默认键图交换左右延伸列生成（键位跟随模块走）。
 *
 *   布局槽位：槽位 A 直接使用默认键图；槽位 B 由默认键图交换左右延伸列生成，
 *   体现“模块互换后键位跟随模块走”（4.2 节）。主体列两槽位完全相同。
 *******************************************************************************/

#include "Keymap.h"
#include "AppConfig.h"
#include "Vial.h"

/* ------------------------------------------------------------------ *
 *  内部状态
 * ------------------------------------------------------------------ */
/* 当前生效键图：双层槽位 × 4 层 × 5 行 × 19 列 */
static uint16_t s_keymap[LAYOUT_SLOT_COUNT][LAYER_COUNT][ROW_TOTAL][COL_TOTAL];

static uint8_t s_base_layer;        /* 基础层（TG/TO/DF 可改，默认 0）      */
static uint8_t s_momentary_mask;    /* 瞬时层位图：bit(layer)=1 表示按住    */
static uint8_t s_layout_slot;       /* 当前布局槽位 A/B                     */
static uint8_t s_os_mode;           /* 0=Win，1=Mac                          */

/* ------------------------------------------------------------------ *
 *  默认键图（槽位 A：左 F 区 + 主体 + 右 PAD）
 *  记法：每行 19 项 = 左4 + 主体11 + 右4
 * ------------------------------------------------------------------ */
static const uint16_t s_default_slot_a[LAYER_COUNT][ROW_TOTAL][COL_TOTAL] =
{
    /* ============ 层 0：BASE（基础层，照抄《键盘层.docx》base 层） ============ */
    {
        /* r0  / - Ent | Esc 1..0 - + Bspc Del */
        { KC_SLSH      , KC_MINS      , KC_ENT       , KC_ESC       ,
          KC_1         , KC_2         , KC_3         , KC_4         , KC_5         , KC_6         , KC_7         , KC_8         , KC_9         , KC_0         ,
          KC_MINS      , KC_EQL       , KC_BSPC      , KC_DEL       , KC_NO         },
        /* r1  7 8 9 | Tab Q..P [ ] \ Home */
        { KC_7         , KC_8         , KC_9         , KC_TAB       ,
          KC_Q         , KC_W         , KC_E         , KC_R         , KC_T         , KC_Y         , KC_U         , KC_I         , KC_O         , KC_P         ,
          KC_LBRC      , KC_RBRC      , KC_BSLS      , KC_HOME      , KC_NO         },
        /* r2  4 5 6 | Caps A..L ; ' Ent PgUp */
        { KC_4         , KC_5         , KC_6         , KC_CAPS      ,
          KC_A         , KC_S         , KC_D         , KC_F         , KC_G         , KC_H         , KC_J         , KC_K         , KC_L         , KC_SCLN      ,
          KC_QUOT      , KC_ENT       , KC_PGUP      , KC_NO        , KC_NO         },
        /* r3  1 2 3 | LSh Z../ RSh Up PgDn */
        { KC_1         , KC_2         , KC_3         , KC_LSFT      ,
          KC_Z         , KC_X         , KC_C         , KC_V         , KC_B         , KC_N         , KC_M         , KC_COMM      , KC_DOT       , KC_SLSH      ,
          KC_RSFT      , KC_UP        , KC_PGDN      , KC_NO        , KC_NO         },
        /* r4  0 . Fn | Ctrl Win Alt Spc RAlt Fn RCtrl ← ↓ → */
        { KC_0         , KC_DOT       , MO(LAYER_FN) , KC_LCTL      ,
          KC_LGUI      , KC_LALT      , KC_SPC       , KC_RALT      , MO(LAYER_FN) , KC_RCTL      , KC_LEFT      , KC_DOWN      , KC_RGHT      , KC_NO        ,
          KC_NO        , KC_NO        , KC_NO        , KC_NO        , KC_NO         },
    },
    /* ============ 层 1：FN（Fn 层，主体数字行 = ` F1–F12） ============ */
    {
        /* r0  / - Ent | Esc 1..0 - + Bspc Del */
        { KC_F1        , KC_F2        , KC_F3        , KC_GRV       ,
          KC_F1        , KC_F2        , KC_F3        , KC_F4        , KC_F5        , KC_F6        , KC_F7        , KC_F8        , KC_F9        , KC_F10       ,
          KC_F11       , KC_F12       , KC_NO        , KC_NO        , KC_NO         },
        /* r1  7 8 9 | Tab Q..P [ ] \ Home */
        { KC_F4        , KC_F5        , KC_F6        , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r2  4 5 6 | Caps A..L ; ' Ent PgUp */
        { KC_F7        , KC_F8        , KC_F9        , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r3  1 2 3 | LSh Z../ RSh Up PgDn */
        { KC_F10       , KC_F11       , KC_F12       , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r4  0 . Fn | Ctrl Win Alt Spc RAlt Fn RCtrl ← ↓ → */
        { KC_TRNS      , KC_TRNS      , MO(LAYER_FN) , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , MO(LAYER_FN) , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
    },
    /* ============ 层 2：SYM（符号层，~!@#$ 等由 Shift 组合输出） ============ */
    {
        /* r0  / - Ent | Esc 1..0 - + Bspc Del */
        { KC_NO        , KC_NO        , KC_NO        , LSFT(KC_GRV) ,
          LSFT(KC_1)   , LSFT(KC_2)   , LSFT(KC_3)   , LSFT(KC_4)   , LSFT(KC_5)   , LSFT(KC_6)   , LSFT(KC_7)   , LSFT(KC_8)   , LSFT(KC_9)   , LSFT(KC_0)   ,
          LSFT(KC_MINS), LSFT(KC_EQL) , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r1  7 8 9 | Tab Q..P [ ] \ Home */
        { KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , LSFT(KC_BSLS), KC_TRNS      , KC_TRNS       },
        /* r2  4 5 6 | Caps A..L ; ' Ent PgUp */
        { KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , LSFT(KC_SCLN),
          LSFT(KC_QUOT), KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r3  1 2 3 | LSh Z../ RSh Up PgDn */
        { KC_TRNS      , KC_TRNS      , KC_TRNS      , MO(LAYER_SYMBOL),
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , LSFT(KC_COMM), LSFT(KC_DOT) , LSFT(KC_SLSH),
          MO(LAYER_SYMBOL), KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r4  0 . Fn | Ctrl Win Alt Spc RAlt Fn RCtrl ← ↓ → */
        { KC_TRNS      , KC_TRNS      , MO(LAYER_FN) , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , MO(LAYER_FN) , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
    },
    /* ============ 层 3：FUNC（功能层，BT1/BT2/BT3） ============ */
    {
        /* r0  / - Ent | Esc 1..0 - + Bspc Del */
        { KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_BT1       , KC_BT2       , KC_BT3       , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r1  7 8 9 | Tab Q..P [ ] \ Home */
        { KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r2  4 5 6 | Caps A..L ; ' Ent PgUp */
        { KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r3  1 2 3 | LSh Z../ RSh Up PgDn */
        { KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
        /* r4  0 . Fn | Ctrl Win Alt Spc RAlt Fn RCtrl ← ↓ → */
        { KC_TRNS      , KC_TRNS      , MO(LAYER_FN) , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , MO(LAYER_FN) , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      ,
          KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS      , KC_TRNS       },
    },
};

/* ------------------------------------------------------------------ *
 *  初始化
 * ------------------------------------------------------------------ */
/* 重新生成指定布局槽位的默认键图（存储失效 / 换槽位 / VIA 恢复默认时回退） */
void Keymap_LoadDefaults(uint8_t slot)
{
    uint8_t l, r, c;

    if (slot >= LAYOUT_SLOT_COUNT)
    {
        return;
    }

    for (l = 0; l < LAYER_COUNT; l++)
    {
        for (r = 0; r < ROW_TOTAL; r++)
        {
            if (slot == LAYOUT_SLOT_A)
            {
                for (c = 0; c < COL_TOTAL; c++)
                {
                    s_keymap[slot][l][r][c] = s_default_slot_a[l][r][c];
                }
            }
            else
            {
                /* 槽位 B：原理图只有一组共享模块列（J2/J3 同名并联，Q7），
                 * 无左右独立侧别，故不再做"左右延伸列对调"，与槽位 A 同图。
                 * 双槽位保留为 Vial 存储版本 3 / 布局接口兼容的占位，
                 * 待 Q7 与 Q2/Q15 配列冻结后再恢复对调逻辑。 */
                for (c = 0; c < COL_TOTAL; c++)
                {
                    s_keymap[slot][l][r][c] = s_default_slot_a[l][r][c];
                }
            }
        }
    }
}

void Keymap_Init(void)
{
    Keymap_LoadDefaults(LAYOUT_SLOT_A);
    Keymap_LoadDefaults(LAYOUT_SLOT_B);

    Keymap_ResetLayers();
    s_layout_slot = LAYOUT_SLOT_A;
    s_os_mode     = Config_GetOSMode();   /* A2：从配置区恢复 Win/Mac */
}
void Keymap_ResetLayers(void)
{
    s_base_layer     = LAYER_BASE;
    s_momentary_mask = 0;
}

/* ------------------------------------------------------------------ *
 *  查询
 * ------------------------------------------------------------------ */
uint16_t Keymap_GetKeycode(uint8_t layer, uint8_t row, uint8_t col)
{
    if (layer >= LAYER_COUNT || row >= ROW_TOTAL || col >= COL_TOTAL)
    {
        return KC_NO;
    }
    return s_keymap[s_layout_slot][layer][row][col];
}

uint16_t Keymap_GetActiveKeycode(uint8_t row, uint8_t col)
{
    uint8_t  top;
    int8_t   l;

    if (row >= ROW_TOTAL || col >= COL_TOTAL)
    {
        return KC_NO;
    }

    top = Keymap_GetActiveLayer();
    /* 从最高生效层向下查找，KC_TRNS 继续下一层，其余（含 KC_NO）返回 */
    for (l = (int8_t)top; l >= 0; l--)
    {
        uint16_t kc = s_keymap[s_layout_slot][l][row][col];
        if (kc == KC_TRNS)
        {
            continue;
        }
        return kc;
    }
    return KC_NO;
}

uint8_t Keymap_GetActiveLayer(void)
{
    int8_t l;
    for (l = (LAYER_COUNT - 1); l >= 0; l--)
    {
        if (s_momentary_mask & (1u << l))
        {
            return (uint8_t)l;
        }
    }
    return s_base_layer;
}

uint8_t Keymap_GetBaseLayer(void)
{
    return s_base_layer;
}

void Keymap_SetMomentaryMask(uint8_t mask)
{
    /* 只保留有效层位（LAYER_COUNT 位以内） */
    s_momentary_mask = (uint8_t)(mask & ((1u << LAYER_COUNT) - 1u));
}

/* ------------------------------------------------------------------ *
 *  层键处理（MO/TG/TO/DF）
 * ------------------------------------------------------------------ */
uint8_t Keymap_ApplyLayerKey(uint16_t kc, uint8_t down)
{
    uint8_t layer;

    if (KC_IS_MO(kc))
    {
        layer = (uint8_t)(kc & QK_LAYER_MASK);
        if (layer < LAYER_COUNT)
        {
            if (down)
            {
                s_momentary_mask |= (uint8_t)(1u << layer);
            }
            else
            {
                s_momentary_mask &= (uint8_t)~(1u << layer);
            }
        }
        return 1;
    }

    if (KC_IS_TG(kc))
    {
        layer = (uint8_t)(kc & QK_LAYER_MASK);
        if (down && layer < LAYER_COUNT)
        {
            s_base_layer = (s_base_layer == layer) ? LAYER_BASE : layer;
        }
        return 1;
    }

    if (KC_IS_TO(kc) || KC_IS_DF(kc))
    {
        layer = (uint8_t)(kc & QK_LAYER_MASK);
        if (down && layer < LAYER_COUNT)
        {
            s_base_layer = layer;
        }
        return 1;
    }

    return 0;
}

/* ------------------------------------------------------------------ *
 *  自定义动作（仅 OS 切换在 Keymap 内处理；BT/灯/休眠由 DevMgr 处理）
 * ------------------------------------------------------------------ */
uint8_t Keymap_ProcessCustom(uint16_t kc, uint8_t down)
{
    if (kc == KC_OS_TOGGLE)
    {
        if (down)
        {
            Keymap_ToggleOSMode();
        }
        return 1;
    }
    return 0;
}

/* ------------------------------------------------------------------ *
 *  槽位 / OS 模式
 * ------------------------------------------------------------------ */
uint8_t Keymap_GetLayoutSlot(void)
{
    return s_layout_slot;
}

void Keymap_SetLayoutSlot(uint8_t slot)
{
    if (slot < LAYOUT_SLOT_COUNT)
    {
        s_layout_slot = slot;
        /* A3：键图缓冲跟着槽位走，并载入该槽位已改过的键 */
        Vial_ReloadForSlot(slot);
    }
}

uint16_t *Keymap_GetVialBuffer(void)
{
    return &s_keymap[s_layout_slot][0][0][0];
}

uint8_t Keymap_GetOSMode(void)
{
    return s_os_mode;
}

void Keymap_SetOSMode(uint8_t mac)
{
    s_os_mode = mac ? 1u : 0u;
    Config_SetOSMode(s_os_mode);      /* A2：掉电保持 */
}

void Keymap_ToggleOSMode(void)
{
    Keymap_SetOSMode(s_os_mode ? 0u : 1u);
}

/* 供 Kbd.h 声明使用 */
uint8_t KB_GetLayoutSlot(void)
{
    return s_layout_slot;
}

uint8_t KB_GetActiveLayer(void)
{
    return Keymap_GetActiveLayer();
}
