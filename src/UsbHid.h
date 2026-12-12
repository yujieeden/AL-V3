/********************************** (C) COPYRIGHT *******************************
 * File Name          : UsbHid.h
 * Description        : USB HID keyboard transport.
 *
 *                      This is the original src/Main.c USB code (standard boot
 *                      keyboard, EP1 IN/OUT, 8-byte reports) split out into its
 *                      own module so that the BLE transport (src/BleKbd.c) can
 *                      live next to it.  Both use the same keypad logic from
 *                      src/Kbd.c.
 *******************************************************************************/

#ifndef __USBHID_H
#define __USBHID_H

#include "CH58x_common.h"

#ifdef __cplusplus
extern "C" {
#endif

/*********************************************************************
 * @fn      UsbHid_Init
 *
 * @brief   USB 设备初始化：端点 RAM、USB_DeviceInit()、使能 USB 中断，
 *          并把键盘报表发送函数注册给 Kbd.c。
 *          调用后会等主机枚举完成(SET_CONFIGURATION)，返回 1 说明主机在；
 *          返回 0 说明插着线的那一头不是 USB 主机(比如只是充电器)，
 *          调用方应该把 UsbHid_Exit() 调一下然后走蓝牙。
 *
 * @return  1-USB 主机已连接并枚举完成, 0-没有 USB 主机
 */
extern uint8_t UsbHid_Init(void);

/*********************************************************************
 * @fn      UsbHid_Exit
 *
 * @brief   关掉 USB 设备口并释放 D+ 上拉电阻。蓝牙模式要用 PB10/PB11 做
 *          射频脚，必须先调这个，否则两条通道会抢引脚。
 *          只能紧跟在 UsbHid_Init() 之后调用(此时还没枚举成功)。
 *
 * @return  none
 */
extern void UsbHid_Exit(void);

/*********************************************************************
 * @fn      UsbHid_Connected
 *
 * @brief   主机是否已经枚举好、可以收报表了。
 *
 * @return  1-可以发, 0-不行
 */
extern uint8_t UsbHid_Connected(void);

/*********************************************************************
 * @fn      UsbHid_SendReport
 *
 * @brief   往端点1写一份 8 字节键盘报表(注册给 Kbd.c 的发送函数)。
 *
 * @param   report  - 8 字节报表
 *
 * @return  1-已写入端点, 0-端点忙或主机还没配置好(调用方稍后重试)
 */
extern uint8_t UsbHid_SendReport(uint8_t *report);

/*********************************************************************
 * @fn      UsbHid_SendConsumerReport
 *
 * @brief   A1: 往端点3写一份 2 字节 Consumer Control 报表(注册给 Kbd.c)。
 *
 * @param   usage - 16bit consumer usage, 0 = 释放
 *
 * @return  1-已写入端点, 0-端点忙或主机还没配置好
 */
extern uint8_t UsbHid_SendConsumerReport(uint16_t usage);

/*********************************************************************
 * @fn      USB_IRQHandler
 *
 * @brief   USB 中断服务程序(处理控制传输和端点1的收发)。
 *
 * @return  none
 */
extern void USB_IRQHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* __USBHID_H */