#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
symbol_check.py — 符号级编译前检查

语法检查通过不代表能编译：还可能“调用了不存在的外部符号/API 签名对不上”。
本脚本针对最容易出问题的两处做交叉核对：

  A. 复用的传输层（UsbHid.c / BleKbd.c / Vial.c）引用的 KB_* 符号，
     新核心层（Kbd.h/Kbd.c）是否全部提供。
  B. 新应用层调用到的 SDK API（GPIO/ADC/UART/TMR0/PFIC/EEPROM 等）
     是否在 StdPeriphDriver 头文件中真实存在。

任一条不通过，编译时就会报 undefined reference / implicit declaration。
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, "..", "src"))
INC = os.path.normpath(os.path.join(HERE, "..", "StdPeriphDriver", "inc"))

NEW_C = ["Board.c", "Kbd.c", "Keymap.c", "Debounce.c", "Hid.c", "Consumer.c",
         "Adc.c", "Module.c", "Slider.c", "Led.c", "DevMgr.c", "Sleep.c",
         "Flash.c", "AppConfig.c", "Main.c"]

errors = []


def read(path):
    with open(path, "rb") as f:
        data = f.read()
    for enc in ("utf-8", "gbk", "latin-1"):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    return data.decode("latin-1", errors="replace")


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    return text


def provided_symbols():
    """Kbd.h 声明 + Kbd.c/Keymap.c 定义的符号。"""
    syms = set()
    for f in ["Kbd.h"]:
        t = read(os.path.join(SRC, f))
        for m in re.finditer(r"\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*;", t):
            syms.add(m.group(1))
        for m in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", t):
            syms.add(m.group(1))
    for f in ["Kbd.c", "Keymap.c", "Hid.c", "Consumer.c"]:
        t = strip_comments(read(os.path.join(SRC, f)))
        for m in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", t):
            syms.add(m.group(1))
    # 宏也视为已提供
    for f in ["Kbd.h", "BoardConfig.h", "Keycodes.h"]:
        t = read(os.path.join(SRC, f))
        for m in re.finditer(r"#\s*define\s+([A-Za-z_]\w*)", t):
            syms.add(m.group(1))
    return syms


def check_transport_deps():
    print("=== A. 传输层依赖的 KB_* 是否齐全 ===")
    need = set()
    for f in ["UsbHid.c", "BleKbd.c", "Vial.c"]:
        p = os.path.join(SRC, f)
        if not os.path.exists(p):
            errors.append("缺少复用文件 %s" % f)
            continue
        t = strip_comments(read(p))
        for m in re.finditer(r"\bKB_[A-Za-z0-9_]+", t):
            need.add(m.group(0))
        # 传输层自己 #define 的宏不算外部依赖（如 KB_BLE_TASK_PERIOD）
        for m in re.finditer(r"#\s*define\s+(KB_[A-Za-z0-9_]+)", t):
            need.discard(m.group(1))
    have = provided_symbols()
    missing = sorted(s for s in need if s not in have)
    if missing:
        for s in missing:
            errors.append("传输层需要但未提供: %s" % s)
    else:
        print("  OK：传输层需要的 %d 个 KB_* 全部提供" % len(need))


def sdk_functions():
    """收集 SDK 头文件里声明/定义的函数名。

    坑：`#define XXX(d)  (expr)` 这种宏后面没有分号，若用 `[^;{}]*`
    贪婪跨行，会把后面第一个分号一起吞掉，从而漏掉紧随其后的真实
    函数声明。所以参数表必须禁止跨行、禁止嵌套括号。
    """
    names = set()
    dirs = [INC, os.path.normpath(os.path.join(HERE, "..", "RVMSIS"))]
    decl_pat = re.compile(r"\b([A-Za-z_]\w*)\s*\([^()\n;{}]*\)\s*;")
    inline_pat = re.compile(
        r"(?:RV_STATIC_INLINE|__STATIC_INLINE|static\s+inline)"
        r"[^;{}()]*?\b([A-Za-z_]\w*)\s*\(")
    for d in dirs:
        if not os.path.isdir(d):
            continue
        for fn in os.listdir(d):
            if not fn.endswith(".h"):
                continue
            t = strip_comments(read(os.path.join(d, fn)))
            for m in decl_pat.finditer(t):
                names.add(m.group(1))
            for m in inline_pat.finditer(t):
                names.add(m.group(1))
            # 宏形式的 API（如 GPIOA_SetBits(pin)）
            for m in re.finditer(r"#\s*define\s+([A-Za-z_]\w*)\s*\(", t):
                names.add(m.group(1))
    return names


def strip_literals(text):
    """去掉字符串/字符字面量，避免日志文本里的括号干扰调用点统计。"""
    text = re.sub(r'"(\\.|[^"\\])*"', '""', text)
    text = re.sub(r"'(\\.|[^'\\])*'", "''", text)
    return text


def local_definitions():
    """收集本工程 NEW_C 中真正“定义”的函数（排除纯调用）。"""
    names = set()
    def_pat = re.compile(
        r"^[ \t]*(?:static\s+)?(?:const\s+)?[A-Za-z_][\w \t\*]*?"
        r"\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*\{", re.M)
    for f in NEW_C:
        t = strip_literals(strip_comments(read(os.path.join(SRC, f))))
        for m in def_pat.finditer(t):
            names.add(m.group(1))
        # 传输层里定义的函数（UsbHid_* / BleKbd_* / Vial_*）也算已定义
    for f in ["UsbHid.c", "BleKbd.c", "Vial.c"]:
        t = strip_literals(strip_comments(read(os.path.join(SRC, f))))
        for m in def_pat.finditer(t):
            names.add(m.group(1))
    return names


C_KEYWORDS = {
    "if", "for", "while", "switch", "case", "do", "else", "return", "sizeof",
    "defined", "__attribute__", "va_start", "va_end", "va_arg", "va_list",
    "typedef", "struct", "union", "enum", "static", "inline", "const",
    # 类型名后面紧跟 "(" 是函数指针声明 `u8 (*p)(...)` 或强制类型转换
    "uint8_t", "uint16_t", "uint32_t", "uint64_t", "int8_t", "int16_t",
    "int32_t", "int64_t", "u8", "u16", "u32", "s8", "s16", "s32",
    "void", "char", "short", "int", "long", "float", "double", "unsigned",
    "signed", "bool", "size_t",
}

# 标准库/BLE 协议栈里由 SDK 库（.a）提供、头文件不在 StdPeriphDriver/inc 的符号
EXTERNAL_OK = {
    "memcpy", "memset", "memcmp", "memmove", "strlen", "strcmp", "strcpy",
    "sprintf", "snprintf", "printf", "abs",
    "CH58X_BLEInit", "HAL_Init", "HAL_GetInterTempValue", "HAL_KeyScan",
    "TMOS_SystemProcess", "TMOS_GetSystemClock", "tmos_start_task",
    "tmos_stop_task", "tmos_set_event", "tmos_clear_event",
    "GAPRole_PeripheralInit", "GAPRole_PeripheralStartDevice",
    "GAPRole_TerminateLink", "GAPBondMgr_Peripheral_Init",
    "HidDev_Report", "HidDev_Init", "HidDev_EraseAllBondings",
    "HidDev_Notify", "HidDev_GetIdle", "HidDev_SetIdle",
    "LowPower_Sleep", "LowPower_Halt", "LowPower_Shutdown",
}


def project_macros():
    """本工程头文件/源文件里的 #define（含函数式宏，如 MO(l)、KC_IS_MO(k)）。"""
    names = set()
    for fn in os.listdir(SRC):
        if not fn.endswith((".h", ".c")):
            continue
        t = read(os.path.join(SRC, fn))
        for m in re.finditer(r"#\s*define\s+([A-Za-z_]\w*)", t):
            names.add(m.group(1))
    return names


def pointer_and_var_names():
    """函数指针声明 `u8 (*name)(...)` 与普通全局/静态变量名。

    这些名字出现在 `name(...)` 里是合法调用（通过函数指针），不能报错。
    """
    names = set()
    for f in NEW_C:
        t = strip_literals(strip_comments(read(os.path.join(SRC, f))))
        for m in re.finditer(r"\(\s*\*\s*([A-Za-z_]\w*)\s*\)", t):
            names.add(m.group(1))
        for m in re.finditer(
                r"^[ \t]*(?:static\s+)?(?:const\s+)?[A-Za-z_][\w \t\*]*?"
                r"\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*;", t, re.M):
            names.add(m.group(1))
    for f in ["Kbd.h", "Keymap.h", "Slider.h", "Module.h", "Hid.h"]:
        p = os.path.join(SRC, f)
        if os.path.exists(p):
            t = strip_comments(read(p))
            for m in re.finditer(r"\(\s*\*\s*([A-Za-z_]\w*)\s*\)", t):
                names.add(m.group(1))
    return names


def check_call_coverage():
    """C 段：把所有调用点过一遍，剩下的“既不是本地定义、也不在 SDK 头、
    也不在已知外部库”的名字就是编译时最可能炸的地方。"""
    print("=== C. 调用点全覆盖检查（本地定义 ∪ SDK ∪ 宏 ∪ 函数指针）===")
    sdk = sdk_functions()
    local = local_definitions() | project_macros() | pointer_and_var_names()
    call_pat = re.compile(r"\b([A-Za-z_]\w*)\s*\(")

    unknown = {}
    total = 0
    for f in NEW_C:
        t = strip_literals(strip_comments(read(os.path.join(SRC, f))))
        # __attribute__((aligned(4))) 这类编译器扩展先整体剥掉
        t = re.sub(r"__attribute__\s*\(\(.*?\)\)", " ", t, flags=re.S)
        for m in call_pat.finditer(t):
            name = m.group(1)
            if name in C_KEYWORDS:
                continue
            pos = m.start()
            # 去掉自定义宏定义行（#define XXX( ... )）误判
            line_start = t.rfind("\n", 0, pos) + 1
            if t[line_start:pos].lstrip().startswith("#"):
                continue
            total += 1
            if name in local or name in sdk or name in EXTERNAL_OK:
                continue
            unknown.setdefault(name, set()).add(f)

    if unknown:
        for n in sorted(unknown):
            errors.append("无法解析的调用: %s()  [出现在 %s]"
                          % (n, ", ".join(sorted(unknown[n]))))
    else:
        print("  OK：%d 个调用点全部可解析" % total)
    print("  已知符号 %d 个（其中 SDK %d 个）" % (len(local | sdk), len(sdk)))


def check_sdk_api():
    print("=== B. 调用的 SDK API 是否真实存在 ===")
    sdk = sdk_functions()
    # 这些是应用层/标准库/关键字，不算 SDK
    local_prefix = re.compile(
        r"^(KB_|Keymap_|Hid_|Consumer_|Adc_|Module_|Slider_|Led_|DevMgr_|Sleep_|"
        r"Flash_|Board_|Debounce_|Vial_|UsbHid_|BleKbd_|main$|"
        r"TMR0_IRQHandler$|GPIOA_IRQHandler$|GPIOB_IRQHandler$)")
    # 需要重点核对的 SDK 调用前缀
    sdk_prefix = re.compile(
        r"^(GPIO|ADC_|UART|TMR[0-3]_|PFIC_|EEPROM_|FLASH_|mDelay|LowPower_|"
        r"SetSysClock|CH58X_BLEInit|HAL_Init|HAL_|TMOS_|GAPRole_|HidDev_)")

    callables = set()
    for f in NEW_C:
        t = strip_literals(strip_comments(read(os.path.join(SRC, f))))
        for m in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", t):
            name = m.group(1)
            if name in C_KEYWORDS:
                continue
            if local_prefix.match(name):
                continue
            if sdk_prefix.match(name):
                callables.add(name)

    missing = sorted(n for n in callables if n not in sdk and n not in EXTERNAL_OK)
    if missing:
        for n in missing:
            errors.append("调用了 SDK 中未找到的函数: %s" % n)
    else:
        print("  OK：%d 个 SDK 调用全部能在头文件中找到" % len(callables))


def check_decl_defined():
    """D 段：头文件里声明的函数，工程里是否真有实现（防 undefined reference）。"""
    print("=== D. 声明/实现一致性（防链接期 undefined reference）===")
    defined = local_definitions()

    hdr_pat = re.compile(
        r"^[ \t]*(?:extern\s+)?(?:const\s+)?[A-Za-z_][\w \t\*]*?"
        r"\b([A-Za-z_]\w*)\s*\([^;{}\n]*\)\s*;", re.M)
    declared = {}
    for fn in sorted(os.listdir(SRC)):
        if not fn.endswith(".h"):
            continue
        t = strip_literals(strip_comments(read(os.path.join(SRC, fn))))
        # 函数指针 extern 不是“函数声明”，先剔掉
        t = re.sub(r"\(\s*\*\s*[A-Za-z_]\w*\s*\)\s*\([^)]*\)", " ", t)
        for m in hdr_pat.finditer(t):
            name = m.group(1)
            if name in C_KEYWORDS:
                continue
            declared.setdefault(name, fn)

    missing = sorted(n for n, h in declared.items()
                     if n not in defined and n not in EXTERNAL_OK)
    if missing:
        for n in missing:
            errors.append("%s 中声明但工程里找不到实现: %s()" % (declared[n], n))
    else:
        print("  OK：%d 个对外声明全部有实现" % len(declared))


def check_extern_vars():
    """E 段：头文件里的 extern 变量，是否在某 .c 里真有定义。

    C 语言的经典坑：头文件写了 extern u8 KB_Report[8]; 但 .c 里忘了写
    u8 KB_Report[8]; —— 编译全过，链接报 undefined reference。
    """
    print("=== E. extern 变量是否有定义实体 ===")
    ext_pat = re.compile(
        r"^[ \t]*extern\s+[A-Za-z_][\w \t\*]*?\b([A-Za-z_]\w*)"
        r"\s*(?:\[[^\]]*\]\s*)?;", re.M)
    srcs = {}
    for f in NEW_C + ["UsbHid.c", "BleKbd.c", "Vial.c"]:
        srcs[f] = strip_literals(strip_comments(read(os.path.join(SRC, f))))

    bad = []
    checked = 0
    for fn in sorted(os.listdir(SRC)):
        if not fn.endswith(".h"):
            continue
        t = strip_comments(read(os.path.join(SRC, fn)))
        for m in ext_pat.finditer(t):
            name = m.group(1)
            if name in C_KEYWORDS:
                continue
            checked += 1
            found = False
            for body in srcs.values():
                pat = (r"^[ \t]*(?!extern\b)[A-Za-z_][\w \t\*]*?\b"
                       + re.escape(name) + r"\s*(?:\[[^\]]*\]\s*)?(=|;)")
                if re.search(pat, body, re.M):
                    found = True
                    break
            if not found:
                bad.append("%s 中 extern 的 %s 没有定义" % (fn, name))
    for b in bad:
        errors.append(b)
    if not bad:
        print("  OK：%d 个 extern 变量全部有定义实体" % checked)


def main():
    check_transport_deps()
    check_sdk_api()
    check_call_coverage()
    check_decl_defined()
    check_extern_vars()
    print()
    if errors:
        print("!!! 符号检查发现 %d 项问题：" % len(errors))
        for e in errors:
            print("  [E] " + e)
        return 1
    print("符号检查通过")
    return 0


if __name__ == "__main__":
    sys.exit(main())
