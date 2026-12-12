/********************************** (C) COPYRIGHT *******************************
 * File Name          : Debounce.c
 * Description        : 时间戳去抖器实现（说明书 4.1 节 matrix_update 逻辑）
 *
 *   算法（逐字对应说明书 4.1 的示例代码，但更健壮）：
 *     1) 原始电平变化时记录时间戳 t_edge；
 *     2) 若“原始态 != 稳定态”，则等够对应阈值：
 *          按下阈值 need = raw ? DOWN_MS : UP_MS；
 *     3) 时间到则把稳定态跟到原始态，并报告“稳定态变化”。
 *
 *   关键点：DOWN_MS(5) < UP_MS(10)，所以按下响应快、抬起判定慢，
 *   正好吸收磁吸触点瞬断（表现为电平抖动，10ms 可吸收）。
 *******************************************************************************/

#include "Debounce.h"

void Debounce_Init(DebounceKey_t *k)
{
    if (k == 0)
    {
        return;
    }
    k->raw    = 0;
    k->stable = 0;
    k->t_edge = 0;
}

uint8_t Debounce_Update(DebounceKey_t *k, uint8_t raw, uint32_t now_ms,
                        uint16_t down_ms, uint16_t up_ms, uint8_t *out)
{
    uint8_t  changed = 0;
    uint16_t need;

    if (k == 0)
    {
        return 0;
    }

    raw = raw ? 1u : 0u;   /* 规范化成 0/1 */

    /* 原始电平发生变化：记录边沿时间戳 */
    if (raw != k->raw)
    {
        k->raw    = raw;
        k->t_edge = now_ms;
    }

    /* 原始态与稳定态不一致，且已保持足够时间，则翻转稳定态 */
    if (k->raw != k->stable)
    {
        need = k->raw ? down_ms : up_ms;    /* 按下用短阈值，抬起用长阈值 */
        /* 用无符号差值比较，天然处理 32 位计数回绕 */
        if ((uint32_t)(now_ms - k->t_edge) >= (uint32_t)need)
        {
            k->stable = k->raw;
            changed   = 1;
        }
    }

    if (out != 0)
    {
        *out = k->stable;
    }
    return changed;
}
