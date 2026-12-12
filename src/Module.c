/********************************** (C) COPYRIGHT *******************************
 * File Name          : Module.c
 * Description        : 模块识别与换图实现
 *
 *   按说明 C7/Q4：原理图 V_ID 在主板侧 NC，无左右独立 ID 信号源，
 *   故识别退化为"未接入/已接入"二态占位，窗口判定由
 *   MODULE_ID_ADC_ENABLE 编译开关保留，待改板后启用。
 *******************************************************************************/

#include "Module.h"
#include "Adc.h"
#include "Keymap.h"
#include "Kbd.h"
#include "BoardConfig.h"

/* 每侧识别状态 */
typedef struct
{
    ModuleType_t confirmed;     /* 已确认类型           */
    ModuleType_t candidate;     /* 本次候选类型         */
    uint8_t      count;         /* 候选连续次数         */
} ModState_t;

static ModState_t  s_mod[SIDE_COUNT];
static LayoutSlot_t s_layout;
static uint8_t     s_conflict;
static uint32_t    s_last_tick;
static uint8_t     s_swap_lock;         /* 换图 100ms 锁（只记账不转发）   */
static uint32_t    s_swap_lock_tick;

/* 把一个 ADC 读数分类为模块类型（ID 通道只区分 F / PAD / 无）。
 * 窗口 + 迟滞：进入窗口才算识别成功，已确认类型离开超过 ±HYST 才失效
 * （说明第八节 / 报告 1.2、3.1 的 C20）。 */
static ModuleType_t classify(uint16_t v, ModuleType_t cur)
{
    int32_t  h  = MOD_ID_WINDOW_HYST;
    int32_t  vi = (int32_t)v;
    int32_t  lo, hi;

    /* F 区窗口 */
    lo = (cur == MOD_F) ? (ADC_TH_F_LOW - h) : ADC_TH_F_LOW;
    hi = (cur == MOD_F) ? (ADC_TH_F_HIGH + h) : ADC_TH_F_HIGH;
    if (vi >= lo && vi <= hi)
    {
        return MOD_F;
    }
    /* PAD 窗口 */
    lo = (cur == MOD_PAD) ? (ADC_TH_PAD_LOW - h) : ADC_TH_PAD_LOW;
    hi = (cur == MOD_PAD) ? (ADC_TH_PAD_HIGH + h) : ADC_TH_PAD_HIGH;
    if (vi >= lo && vi <= hi)
    {
        return MOD_PAD;
    }
    /* 未接入时通道悬空，读数不可作为合法输入 */
    return MOD_NONE;
}

/* 根据左右模块组合推导布局槽位（4.2：只有两类合法组合） */
static LayoutSlot_t derive_layout(ModuleType_t left, ModuleType_t right)
{
    if (left == MOD_F && right == MOD_PAD)
    {
        return LAYOUT_SLOT_A;       /* 左 F 右 PAD */
    }
    if (left == MOD_PAD && right == MOD_F)
    {
        return LAYOUT_SLOT_B;       /* 左 PAD 右 F */
    }
    /* 其他组合（如单侧 / 无模块）保持当前槽位，键图只留主体 */
    return s_layout;
}

void Module_Init(void)
{
#if MODULE_ID_ADC_ENABLE
    uint16_t lv = Adc_ReadLeftID();
    uint16_t rv = Adc_ReadRightID();
#else
    uint16_t lv = 0;        /* 无信号源：二态"未接入"占位（Q4） */
    uint16_t rv = 0;
#endif

    s_mod[SIDE_LEFT].confirmed  = classify(lv, MOD_NONE);
    s_mod[SIDE_LEFT].candidate  = s_mod[SIDE_LEFT].confirmed;
    s_mod[SIDE_LEFT].count      = 0;

    s_mod[SIDE_RIGHT].confirmed = classify(rv, MOD_NONE);
    s_mod[SIDE_RIGHT].candidate = s_mod[SIDE_RIGHT].confirmed;
    s_mod[SIDE_RIGHT].count     = 0;

    s_conflict        = 0;
    s_swap_lock       = 0;
    s_swap_lock_tick  = KB_Tick;
    s_layout   = derive_layout(s_mod[SIDE_LEFT].confirmed, s_mod[SIDE_RIGHT].confirmed);
    Keymap_SetLayoutSlot((uint8_t)s_layout);
    s_last_tick = KB_Tick;
}

/* 单侧识别：迟滞 + 连续确认 */
static void update_side(Side_t side, uint16_t v)
{
    ModuleType_t t = classify(v, s_mod[side].confirmed);
    ModState_t  *m = &s_mod[side];

    if (t == m->candidate)
    {
        if (m->count < 255)
        {
            m->count++;
        }
    }
    else
    {
        m->candidate = t;
        m->count     = 0;
    }

    if (m->count >= MOD_ID_CONFIRM_CNT && m->confirmed != m->candidate)
    {
        m->confirmed = m->candidate;    /* 确认变化 */
    }
}

void Module_Task(void)
{
#if MODULE_ID_ADC_ENABLE
    uint16_t lv, rv;
#else
    uint16_t lv = 0, rv = 0;
#endif
    ModuleType_t lt, rt;
    LayoutSlot_t new_layout;

    /* 10ms 采样一轮 */
    if ((uint32_t)(KB_Tick - s_last_tick) < ADC_POS_PERIOD_MS)
    {
        return;
    }
    s_last_tick = KB_Tick;

#if MODULE_ID_ADC_ENABLE
    lv = Adc_ReadLeftID();
    rv = Adc_ReadRightID();
#endif

    update_side(SIDE_LEFT, lv);
    update_side(SIDE_RIGHT, rv);

    lt = s_mod[SIDE_LEFT].confirmed;
    rt = s_mod[SIDE_RIGHT].confirmed;

    /* 两侧同时有效：按"优先左"处理并置异常标志（灯提示由 DevMgr 消费） */
    if (lt != MOD_NONE && rt != MOD_NONE &&
        lt != rt && ((lt == MOD_F && rt == MOD_F) || (lt == MOD_PAD && rt == MOD_PAD)))
    {
        s_conflict = 1;
    }
    else
    {
        s_conflict = 0;
    }

    new_layout = derive_layout(lt, rt);
    if (new_layout != s_layout)
    {
        /* 换图前先释放旧键态，避免半插状态产生鬼键（说明书 4.2 换图流程） */
        KB_ResetReport();
        s_layout = new_layout;
        Keymap_SetLayoutSlot((uint8_t)s_layout);
        Keymap_ResetLayers();

        /* 换图 100ms 锁：期间矩阵事件只记账不转发（MODULE_SWAP_LOCK_MS） */
        s_swap_lock      = 1;
        s_swap_lock_tick = KB_Tick;
    }
}

/* 换图锁查询：Kbd.c 在报表/消费类发送前调用 */
uint8_t Module_IsSwapLocked(void)
{
    if (!s_swap_lock)
    {
        return 0;
    }
    if ((uint32_t)(KB_Tick - s_swap_lock_tick) >= MODULE_SWAP_LOCK_MS)
    {
        s_swap_lock = 0;
        return 0;
    }
    return 1;
}

ModuleType_t Module_GetType(Side_t side)
{
    if (side >= SIDE_COUNT)
    {
        return MOD_NONE;
    }
    return s_mod[side].confirmed;
}

LayoutSlot_t Module_GetLayout(void)
{
    return s_layout;
}

uint8_t Module_HasConflict(void)
{
    return s_conflict;
}
