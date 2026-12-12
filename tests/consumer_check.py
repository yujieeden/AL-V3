"""A 组功能接线校验（不参与固件编译）。

检查 A1 Consumer 通道在 USB / BLE 两侧是否真的接通，以及 A3 键图桥接
与 A4 帧率声明是否落地。只做静态文本/字节级核对，替代不了上板验证。
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "src")
PROFILE = os.path.join(ROOT, "BLE_HID", "Profile")

errs = []


def read(path, enc="utf-8"):
    with open(path, "r", encoding=enc, errors="replace") as f:
        return f.read()


def check(ok, msg):
    print(("  [PASS] " if ok else "  [FAIL] ") + msg)
    if not ok:
        errs.append(msg)


def array_tokens(text, name):
    """取数组初始化列表里的全部 token（含宏 / sizeof 表达式）。

    配置描述符里 bNumInterfaces、wTotalLength 以外的长度字段大量使用
    USB_INTERFACE_MAX_NUM、(uint8_t)sizeof(XXXDescr)、DevEPxSIZE 这类表达式，
    只统计纯数字 token 会把它们吃掉，导致长度核对误判。
    """
    m = re.search(r"%s\[\]\s*=\s*\{(.*?)\n\};" % name, text, re.S)
    if not m:
        return None
    body = re.sub(r"//.*", "", m.group(1))
    return [t.strip() for t in body.split(",") if t.strip()]


def array_bytes(text, name):
    toks = array_tokens(text, name)
    if toks is None:
        return None
    return [int(t, 0) for t in toks if re.fullmatch(r"0[xX][0-9a-fA-F]+|\d+", t)]


print("== A1 · USB Consumer 接口 ==")
usb = read(os.path.join(SRC, "UsbHid.c"))
cd = array_bytes(usb, "ConsumerDescr")
check(cd is not None, "ConsumerDescr 存在")
if cd:
    check(cd[0:2] == [0x05, 0x0C], "Usage Page = Consumer (0x0C)")
    check(cd.count(0xA1) == cd.count(0xC0) == 1, "Application Collection 配对")
    check(0x81 in cd, "含 Input 项")
    check(cd[cd.index(0x75) + 1] == 0x10, "Report Size = 16bit（对应 2 字节 usage）")
cfg = array_bytes(usb, "MyCfgDescr")
cfg_tok = array_tokens(usb, "MyCfgDescr")
check(cfg is not None, "MyCfgDescr 存在")
if cfg:
    total = int(cfg_tok[2], 0) | (int(cfg_tok[3], 0) << 8)
    check(cfg_tok[:2] == ["0x09", "0x02"] and total == len(cfg_tok),
          "wTotalLength(%d) 与配置描述符 token 数(%d) 一致" % (total, len(cfg_tok)))
    check(cfg_tok[4] == "USB_INTERFACE_MAX_NUM" and
          re.search(r"#define\s+USB_INTERFACE_MAX_NUM\s+3\b", usb) is not None,
          "bNumInterfaces = 3（键盘 / raw HID / Consumer）")
    check("(uint8_t)sizeof(ConsumerDescr)" in cfg_tok, "接口 2 引用 ConsumerDescr 长度")
    check("DevEP3SIZE" in cfg_tok, "接口 2 引用 DevEP3SIZE")
    check(0x83 in cfg, "含 EP3 IN 端点描述符")
check("EP3_GetINSta()" in usb and "DevEP3_IN_Deal" in usb, "EP3 发送路径完整")
check("pEP3_RAM_Addr = EP3_Databuf" in usb, "EP3 RAM 地址已设置")
check("UIS_TOKEN_IN | 3" in usb, "EP3 IN 完成中断已处理")
check(usb.count("KB_SetConsumerSendFunc(UsbHid_SendConsumerReport)") == 2,
      "USB 初始化两条分支均注册了 Consumer 发送钩子")
check("USB_INTERFACE_MAX_INDEX      2" in usb, "Report_Value/Idle_Value 数组已扩到接口 2")

print("== A1 · BLE Consumer Report ==")
svc = read(os.path.join(PROFILE, "hidkbdservice.c"))
rm = array_bytes(svc, "hidReportMap")
check(rm is not None, "hidReportMap 存在")
if rm:
    check(rm.count(0xA1) == rm.count(0xC0) == 2, "两个 Application Collection 配对")
    check([0x05, 0x0C] in [rm[i:i + 2] for i in range(len(rm) - 1)],
          "含 Consumer Usage Page")
check("HID_RPT_ID_CONSUMER_IN" in read(os.path.join(PROFILE, "include", "hidkbdservice.h")),
      "头文件定义 Consumer Report ID")
# 属性表条目数 vs 枚举项数
attr = re.search(r"hidAttrTbl\[\]\s*=\s*\{(.*?)\n\};", svc, re.S)
en = re.search(r"enum\s*\{(.*?)\n\};", svc, re.S)
if attr and en:
    n_attr = len(re.findall(r"\{\s*\{ATT_", attr.group(1)))
    n_enum = len([x for x in en.group(1).split(",") if re.search(r"HID_\w+_IDX", x)])
    check(n_attr == n_enum, "属性表条目(%d) 与枚举索引(%d) 一致" % (n_attr, n_enum))
check("hidRptMap[6].id = hidReportRefConsumerIn[0]" in svc, "hidRptMap[6] 已初始化")
check("HID_REPORT_CONSUMER_IN_IDX" in svc and "HID_REPORT_CONSUMER_IN_CCCD_IDX" in svc,
      "Consumer Report 属性与 CCCD 索引齐全")
ble = read(os.path.join(SRC, "BleKbd.c"))
check("KB_SetConsumerSendFunc(BleKbd_SendConsumerReport)" in ble,
      "BLE 初始化注册了 Consumer 发送钩子")
check("HidDev_Report(HID_RPT_ID_CONSUMER_IN" in ble, "BLE 侧调用 HidDev_Report")

print("== A3 · Vial 键图桥接 ==")
vial = read(os.path.join(SRC, "Vial.c"), "gbk")
km = read(os.path.join(SRC, "Keymap.c"))
vh = read(os.path.join(SRC, "Vial.h"), "gbk")
check("static uint16_t (*s_keymap)[MATRIX_ROWS][MATRIX_COLS]" in vial,
      "Vial 键图镜像改为指针")
check("Keymap_GetVialBuffer()" in vial and "uint16_t *Keymap_GetVialBuffer" in km,
      "桥接缓冲接口两端齐全")
check("Vial_ReloadForSlot" in vial and "Vial_ReloadForSlot" in km,
      "槽位切换会重载 Vial 键图")
check("VIAL_STORE_VERSION      3" in vh, "VIAL_STORE_VERSION 已 bump 到 3")
check("VIAL_STORE_SLOT_SIZE" in vh and "VIAL_STORE_SLOT_ADDR" in vial,
      "键图存储按布局槽位分区")
check("hdr[6] != s_store_slot" in vial, "存储头带槽位号校验")
check("Keymap_LoadDefaults" in km and "Keymap_LoadDefaults" in vial,
      "存储失效时回退到 Keymap 默认键图")
# s_store_slot 被 VIAL_STORE_SLOT_ADDR 宏和 6 处代码引用，声明漏了会编译报 undeclared
check(re.search(r"static\s+uint8_t\s+s_store_slot\s*=", vial) is not None,
      "s_store_slot 静态变量有定义实体")

print("== A2 / A4 ==")
cfg_h = read(os.path.join(SRC, "AppConfig.h"))
cfg_c = read(os.path.join(SRC, "AppConfig.c"))
main = read(os.path.join(SRC, "Main.c"))
bc = read(os.path.join(SRC, "BoardConfig.h"))
check("Flash_ReadConfig" in cfg_c and "Flash_SaveConfig" in cfg_c,
      "Config 模块接上 Flash 乒乓存储")
check("Config_Init();" in main and "Config_Task();" in main, "Main 已接线")
check("Config_GetOSMode()" in km and "Config_SetOSMode" in km,
      "os_mode 从配置区读回并写回")
check("FLASH_WRITE_DELAY_MS" in cfg_c, "延迟 100ms 合并落盘")
check("BLE_REPORT_RATE_MAX_HZ       133" in bc and "BLE_REPORT_RATE_MIN_HZ       67" in bc,
      "A4 声明 BLE 实际可达帧率 67–133Hz")
check("DEFAULT_DESIRED_MIN_CONN_INTERVAL    BLE_MIN_CONN_INTERVAL_UNITS" in ble,
      "A4 连接间隔按 7.5–15ms 配置")

print("== 构建文件 ==")
import glob
build_files = glob.glob(os.path.join(ROOT, "obj", "**", "*.mk"), recursive=True) + [
    os.path.join(ROOT, "obj", "makefile"),
    os.path.join(ROOT, "makefile.defs")]
missing = []
for bf in build_files:
    for src in re.findall(r"\.\./([\w/]+\.[cS])", read(bf)):
        if not os.path.exists(os.path.join(ROOT, src)):
            missing.append((os.path.relpath(bf, ROOT), src))
check(not missing, "构建文件引用的源文件全部存在" +
      ("" if not missing else "，缺失 %r" % missing))

print()
if errs:
    print("发现 %d 项问题" % len(errs))
    sys.exit(1)
print("A 组接线校验全部通过")
