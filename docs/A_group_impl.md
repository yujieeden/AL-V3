# A 组功能实现说明（A1 / A2 / A3 / A4）

> 方案：**独立通道 + 共享键图缓冲**。
> 消费类控制不塞进 6KRO/NKRO 键盘报表，而是另开一条 HID 通道；VIA 改键不再维护第二份键图，
> 直接改报表路径正在用的那块缓冲。这样传输层复用的 `KB_*` 契约一行都不用动，改动集中在接线层。

## 一、四项功能落地情况

| 编号 | 功能 | 状态 | 核心做法 |
|---|---|---|---|
| A1 | FN 组合 + Consumer 消费类控制 | 已接通 | USB 第三接口 / EP3 IN；BLE 第二个 Application Collection + Report ID 2 |
| A2 | Win/Mac 双系统 | 已接通 | `Config_t` 收口 os_mode，走 Flash A/B 乒乓 + CRC16 掉电保持 |
| A3 | VIA 改键 | 已接通 | `Vial.c` 键图镜像改为指向 `Keymap.c` 当前槽位键图的指针 |
| A4 | 1k 回报率 / 帧率声明 | 已声明 | USB 维持 1kHz；BLE 连接间隔 7.5–15ms，声明 67–133Hz |

### A1 · Consumer 通道

原来 `Consumer.c` 只有「键码 → 16bit usage」的算法层，`KB_SetConsumerSendFunc()` 全工程无调用点，
`KB_ConsumerSend` 恒为 0，按下音量键不会发出任何报表。现在两侧都补齐了实体通路：

**USB 侧**（`src/UsbHid.c`）

- `USB_INTERFACE_MAX_NUM` 2→3，`USB_INTERFACE_MAX_INDEX` 1→2，`DevEP3SIZE 0x08`，
  `Report_Value` / `Idle_Value` 顺势扩到 3 项。
- 新增 `ConsumerDescr[]`（Usage Page 0x0C、16bit usage、1 个 Input 项），
  `MyCfgDescr` 追加接口 2 与 EP3 IN，`wTotalLength = 0x62 = 98` 与描述符 token 数一致。
- `UsbHid_Init()` 设 `pEP3_RAM_Addr = EP3_Databuf`，两条成功分支都注册
  `KB_SetConsumerSendFunc(UsbHid_SendConsumerReport)`；`UsbHid_Exit()` 注销。
- 新增 `case UIS_TOKEN_IN | 3` 处理 EP3 发送完成；`USB_DESCR_TYP_REPORT` 对接口 2 返回 `ConsumerDescr`。

**BLE 侧**（`BLE_HID/Profile/hidkbdservice.c`、`src/BleKbd.c`）

- `hidReportMap` 追加 Consumer Control Collection；`HID_RPT_ID_CONSUMER_IN = 2`，
  `HID_NUM_REPORTS = 7` 保持不变（`hidRptMap[6]` 原本是空槽，正好用上）。
- `hidAttrTbl[]` 补 4 条属性：Report 声明 / Report 特性 / CCCD / Report Reference，
  与枚举末尾 4 个 `HID_REPORT_CONSUMER_*_IDX` 一一对应（30 条属性 / 30 个索引）。
- `Hid_SetParameter` / `Hid_GetParameter` 增加 `HID_RPT_ID_CONSUMER_IN` 分支，
  `Hid_AddService()` 初始化 CCCD 与 `hidRptMap[6]`。
- `BleKbd_SendConsumerReport()` 走 `Hid_SetParameter(..., REPORT_UUID, 2B, report)` →
  `HidDev_Report(2, INPUT, 2B, report)`；`hiddev.c` 的 `hidDevRptById()` 按 id 查到 `hidRptMap[6]`，
  用 `cccdHandle` 查订阅位后 `HidDev_sendNoti()`，链路闭合且复用通用实现，无需改 SDK。

> BLE 侧不需要在 Report Map 里加 `0x85` Report ID 前缀：HOGP 的 notification 发到具体
> characteristic handle，ID 由 Report Reference Descriptor 给出，与原有键盘 Report 的做法一致。

### A2 · Win/Mac 持久化

`Config_t`（8 字节：os_mode / bt_slot / debounce_down_ms / debounce_up_ms / reserved[4]）把散在 RAM 的
持久化状态收口；`Config_Init()` 从 `Flash_ReadConfig()` 读回，字段非法或 CRC 失败则载默认并标脏；
`Config_Task()` 在 `KB_Tick` 上做 100ms 延迟合并落盘 —— BLE 短连接间隔下立即写 flash 容易断连。
`Keymap_SetOSMode()` 写回配置，`Hid_ApplyOSRemap()` 仍在报表打包前做 GUI/Alt 互换，逻辑没动。
Flash 配置页 `0x1800/0x1900`，与 Vial 键图区 `0x1000–0x17FF` 不重叠。

### A3 · Vial 键图桥接

原来 `Vial.c` 有独立 `s_keymap`，VIA 改的是它，报表却读 `Keymap.c` 的
`s_keymap[slot][layer][row][col]`，两套数据互不连通，改键不生效。现在：

- `Vial.c` 的 `s_keymap` 改为指针，初始化时指向 `Keymap_GetVialBuffer()`（当前槽位键图首地址）。
- `VIAL_STORE_VERSION` 2→3，`VIAL_STORE_SLOT_SIZE 0x0400`，slot A=`0x1000`、slot B=`0x1400`；
  `VIAL_STORE_SLOT_ADDR` 按 `s_store_slot` 计算，存储头 `hdr[6]` 写槽位号并校验。
- `vial_load_defaults()` 委托 `Keymap_LoadDefaults(slot)`；`Keymap_SetLayoutSlot()` 调用
  `Vial_ReloadForSlot()` 同步重载、复位层状态，避免换模块后键图还停在旧槽位。

### A4 · 帧率声明

USB 侧 `bInterval=1` 本来就是 1kHz（USB FS SOF 锁死，不能再高）。
BLE 侧不虚报 1kHz，而是把 `DEFAULT_DESIRED_MIN/MAX_CONN_INTERVAL` 改成
`BLE_MIN_CONN_INTERVAL_UNITS 6` / `BLE_MAX_CONN_INTERVAL_UNITS 12`（7.5–15ms），
在 `BoardConfig.h` 声明 `BLE_REPORT_RATE_MAX_HZ 133` / `BLE_REPORT_RATE_MIN_HZ 67`。
这是 BLE 规范下真实可达的上限，不是营销数字。

## 二、改动文件清单

| 文件 | 改动 |
|---|---|
| `src/UsbHid.c` / `UsbHid.h` | 第三接口、EP3、ConsumerDescr、发送钩子、中断分支 |
| `BLE_HID/Profile/hidkbdservice.c` | Report Map、4 条属性、CCCD、`hidRptMap[6]`、Set/Get 分支 |
| `BLE_HID/Profile/include/hidkbdservice.h` | `HID_RPT_ID_CONSUMER_IN 2` |
| `src/BleKbd.c` | 连接间隔宏、Consumer 钩子、`BleKbd_SendConsumerReport()` |
| `src/AppConfig.h` / `AppConfig.c` | 新建，持久化配置 + 延迟落盘（原名 `Config.h/.c`，因与 WCH `CONFIG.h` 大小写碰撞改名） |
| `src/Keymap.h` / `Keymap.c` | `Keymap_LoadDefaults` / `Keymap_GetVialBuffer` / 槽位重载 |
| `src/Vial.h` / `Vial.c` | 键图指针化、版本 3、槽位分区存储、`Vial_ReloadForSlot` |
| `src/BoardConfig.h` | BLE 连接间隔与帧率声明 |
| `src/Main.c` | `Config_Init()` / `Config_Task()` 接线 |
| `tests/syntax_check.py` | `NEW_H` 补 `AppConfig.h`；include 解析改大小写精确匹配 |
| `tests/symbol_check.py` | `NEW_C` 补 `AppConfig.c` |
| `tests/consumer_check.py` | 新建，A 组接线校验；描述符 token 统计支持宏 / `sizeof` 表达式 |

## 三、静态验证结果

```
syntax_check.py     结构/语法检查通过（0 项警告），15 个源文件 pycparser 全过
symbol_check.py     15 个 KB_* 契约、31 个 SDK 调用、358 个调用点、111 个声明、13 个 extern 全通过
logic_test.py       去抖 / HID / 消费类 / 电量 / 层穿透 / 模块窗口 / 滑阻 / CRC16 共 49 项全通过
consumer_check.py   A1 USB 16 项 + A1 BLE 9 项 + A3 7 项 + A2/A4 6 项，全部通过
```

验证过程中修掉的两个**检查脚本**问题（不是固件 bug）：

1. Windows 文件系统大小写不敏感，`tests/stubs/CONFIG.h`（SDK stub）误命中 `#include "Config.h"`，
   导致 `Config_t` 定义被空 stub 吃掉、pycparser 报 `Missing type in declaration`；
   同时 `NEW_H` 漏了 `Config.h` 造成 9 条隐式声明警告。
2. `consumer_check.py` 只统计纯数字 token，把 `USB_INTERFACE_MAX_NUM`、
   `(uint8_t)sizeof(ConsumerDescr)`、`DevEP3SIZE` 等表达式漏算，
   误报 `wTotalLength` 与 `bNumInterfaces`；改为按 token 总数核对（98 = 0x62）。

### 首次真编译暴露的问题（`Config.h` 命名冲突）

挂上 MounRiver 工程壳后首次增量构建，`BleKbd.c` / `Main.c` 报出
`unknown type name 'tmosTaskID' / 'tmosEvents' / 'bStatus_t' / 'gattAttribute_t' / 'gapRolesStateNotify_t'`
以及 `INVALID_TASK_ID`、`GAP_CONNHANDLE_INIT`、`GAP_ADTYPE_FLAGS`、`BLE_MEMHEAP_SIZE` 未定义。
全部是同一个根因，不是 A 组代码写错：

- WCH 协议栈的配置头是 `BLE_HID/HAL/include/config.h`（内部注释写作 `CONFIG.h`），
  `BleKbd.c:23`、`Main.c:34` 与 SDK 各文件都用 `#include "CONFIG.h"` 引它。
- 我们 A2 新建的 `src/Config.h` 在 Windows 大小写不敏感下与之同名，且**引号 include 优先查
  当前源文件目录**、`-I".../src"` 又排在 `-I".../BLE_HID/HAL/include"` 之前，于是所有
  `#include "CONFIG.h"` 全部命中了我们的 `Config.h`。
- 雪上加霜的是两边 include guard 都是 `__CONFIG_H`，先被包含的那份会把另一份整个屏蔽。
  结果是 `CH58xBLE_LIB.h` 从未被引入，BLE 栈类型与 `BLE_MEMHEAP_SIZE` 默认值全部缺失。

修复：`src/Config.h/.c` 改名为 `src/AppConfig.h/.c`，guard 改 `__APPCONFIG_H`，
`Config_*` API 与 `Config_t` 类型名保持不变；同步更新 `Keymap.c` / `Main.c` 的 include、
`obj/src/subdir.mk` 三段列表、三个检查脚本的清单，并清掉 `obj/` 下 29 个失败构建残留
（旧 `.d` 里仍写着 `../src/Config.h`，不删会让 make 报 `No rule to make target`）。
现在 `#include "CONFIG.h"` 正确解析到 `BLE_HID/HAL/include/config.h`。

## 四、仍需上板验证

静态检查替代不了真编译和实机行为，以下几项必须在 MounRiver / `riscv-none-embed-gcc` 编译并烧录后确认：

- USB 枚举出 3 个接口，主机识别 Consumer Control；EP3 IN 中断与 `ConsumerDescr` 长度匹配。
- BLE 主机订阅 Consumer CCCD 后，按音量 / 静音键能收到 2 字节 notification（注意 `len == 2` 与 Report Map 16bit 一致）。
- 连接间隔是否被主机接受为 7.5–15ms；部分主机（尤其 macOS / iOS）会强制放宽，实测帧率可能低于 133Hz。
- VIA / Vial 客户端改键后立即生效，切换左右模块（槽位 A/B）后两套键图各自正确、不串槽；
  从 v2 升级上来的旧数据应按 `VIAL_STORE_VERSION` 作废并重写。
- 掉电重启后 os_mode、BT slot、去抖参数保持；连续快速切换 Win/Mac 不应触发多次 flash 写。
- `AppConfig.c` 的 `KB_Tick` 溢出回绕、`Flash_SaveConfig()` 与 BLE 射频同时操作的时序。

另外，A 组之外的 B/C/D/E 组功能（`DevMgr_Task()` 空壳、休眠唤醒、Battery Service、IWDG、产测模式）
仍保持原状，不在本次改动范围。
