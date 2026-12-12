/********************************** (C) COPYRIGHT *******************************
 * File Name          : Flash.c
 * Description        : data-flash 持久化实现（A/B 双页 + CRC16）
 *******************************************************************************/

#include "Flash.h"
#include "CH58x_common.h"

/* 页头：magic(2) + version(2) + seq(2) + crc(2) = 8B，后跟数据 */
#define CFG_MAGIC       0x4B42u      /* 'K''B' */
#define CFG_VERSION     0x0001u
#define CFG_HDR_LEN     8u

typedef struct
{
    uint16_t magic;
    uint16_t version;
    uint16_t seq;
    uint16_t crc;
} CfgHdr_t;

static uint16_t s_seq;   /* 当前最大序号，用于选择最新页 */

void Flash_Init(void)
{
    s_seq = 0;
}

uint16_t Flash_Crc16(const uint8_t *p, uint16_t len)
{
    uint16_t crc = 0xFFFFu;
    uint16_t i;
    uint8_t  b;

    if (p == 0)
    {
        return 0;
    }
    for (i = 0; i < len; i++)
    {
        crc ^= (uint16_t)((uint16_t)p[i] << 8);
        for (b = 0; b < 8; b++)
        {
            if (crc & 0x8000u)
            {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            }
            else
            {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

/* 读一页头，返回 1=头有效（magic/version 正确），out_seq/out_crc 输出 */
static uint8_t read_header(uint32_t addr, uint16_t *out_seq, uint16_t *out_crc)
{
    CfgHdr_t hdr;

    if (EEPROM_READ(addr, &hdr, sizeof(hdr)) != 0)
    {
        return 0;
    }
    if (hdr.magic != CFG_MAGIC || hdr.version != CFG_VERSION)
    {
        return 0;
    }
    if (out_seq) *out_seq = hdr.seq;
    if (out_crc) *out_crc = hdr.crc;
    return 1;
}

uint8_t Flash_ReadConfig(void *cfg, uint16_t len)
{
    uint16_t seq_a = 0, seq_b = 0, crc_a = 0, crc_b = 0;
    uint8_t  ok_a, ok_b;
    uint32_t chosen;
    uint16_t crc_calc;
    uint8_t  hdrbuf[CFG_HDR_LEN];

    if (cfg == 0 || len > FLASH_CFG_MAX_LEN)
    {
        return 0;
    }

    ok_a = read_header(FLASH_CFG_PAGE_A, &seq_a, &crc_a);
    ok_b = read_header(FLASH_CFG_PAGE_B, &seq_b, &crc_b);

    if (!ok_a && !ok_b)
    {
        s_seq = 0;
        return 0;
    }

    /* 选序号较新的一页 */
    if (ok_a && ok_b)
    {
        chosen = (seq_a >= seq_b) ? FLASH_CFG_PAGE_A : FLASH_CFG_PAGE_B;
    }
    else
    {
        chosen = ok_a ? FLASH_CFG_PAGE_A : FLASH_CFG_PAGE_B;
    }

    /* 校验数据 CRC */
    if (EEPROM_READ(chosen + CFG_HDR_LEN, cfg, len) != 0)
    {
        return 0;
    }
    crc_calc = Flash_Crc16((const uint8_t *)cfg, len);
    {
        uint16_t stored = (chosen == FLASH_CFG_PAGE_A) ? crc_a : crc_b;
        if (crc_calc != stored)
        {
            return 0;   /* CRC 不符，当无有效数据 */
        }
    }

    s_seq = (chosen == FLASH_CFG_PAGE_A) ? seq_a : seq_b;
    (void)hdrbuf;
    return 1;
}

uint8_t Flash_SaveConfig(const void *cfg, uint16_t len)
{
    CfgHdr_t hdr;
    uint16_t seq_a = 0, seq_b = 0;
    uint8_t  ok_a, ok_b;
    uint32_t target;

    if (cfg == 0 || len > FLASH_CFG_MAX_LEN)
    {
        return 0;
    }

    ok_a = read_header(FLASH_CFG_PAGE_A, &seq_a, 0);
    ok_b = read_header(FLASH_CFG_PAGE_B, &seq_b, 0);

    /* 写入较旧（序号较小）的一页，实现乒乓 */
    if (ok_a && ok_b)
    {
        target    = (seq_a <= seq_b) ? FLASH_CFG_PAGE_A : FLASH_CFG_PAGE_B;
        s_seq     = ((seq_a >= seq_b) ? seq_a : seq_b) + 1u;
    }
    else if (ok_a)
    {
        target = FLASH_CFG_PAGE_B;
        s_seq  = seq_a + 1u;
    }
    else
    {
        target = FLASH_CFG_PAGE_A;
        s_seq  = 1u;
    }

    hdr.magic   = CFG_MAGIC;
    hdr.version = CFG_VERSION;
    hdr.seq     = s_seq;
    hdr.crc     = Flash_Crc16((const uint8_t *)cfg, len);

    if (EEPROM_ERASE(target, EEPROM_PAGE_SIZE) != 0)
    {
        return 0;
    }
    if (EEPROM_WRITE(target, &hdr, sizeof(hdr)) != 0)
    {
        return 0;
    }
    if (EEPROM_WRITE(target + CFG_HDR_LEN, (void *)cfg, len) != 0)
    {
        return 0;
    }
    return 1;
}
