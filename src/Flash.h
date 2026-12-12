/********************************** (C) COPYRIGHT *******************************
 * File Name          : Flash.h
 * Description        : 4.2 键盘 —— data-flash 持久化（A/B 双页乒乓 + CRC）
 *
 *   说明书第五章：配置区 64B，CRC + 版本号；A/B 双页乒乓 + 写入序号，
 *   上电取“序号新且 CRC 正确”的一页，避免半写掉电整块作废。
 *
 *   data-flash 分区（本项目约定）：
 *     0x1000  Vial 键图（现有 Vial.c 使用）
 *     0x1800  配置页 A
 *     0x1900  配置页 B
 *   页大小 256B，故每页可容纳 248B 有效数据（8B 头）。
 *******************************************************************************/

#ifndef __FLASH_H
#define __FLASH_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FLASH_CFG_PAGE_A    0x1800u
#define FLASH_CFG_PAGE_B    0x1900u
#define FLASH_CFG_MAX_LEN   248u

void Flash_Init(void);

/* CRC16-CCITT（多项式 0x1021，初值 0xFFFF），纯逻辑可单元测试。 */
uint16_t Flash_Crc16(const uint8_t *p, uint16_t len);

/* 从 A/B 页中读最新且 CRC 正确的一份到 cfg。
 * 返回 1=成功读到有效数据，0=无有效数据（全新芯片/两页都坏）。 */
uint8_t Flash_ReadConfig(void *cfg, uint16_t len);

/* 写入配置（写入当前较旧的页，实现乒乓）。
 * 返回 1=成功，0=失败。 */
uint8_t Flash_SaveConfig(const void *cfg, uint16_t len);

#ifdef __cplusplus
}
#endif

#endif /* __FLASH_H */
