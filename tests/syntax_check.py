#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
syntax_check.py — 4.2 键盘固件静态检查（无编译器环境下的替代验证）

本机未安装 riscv-none-embed-gcc / gcc / make，无法交叉编译。为尽可能保证
代码正确，本脚本做三件事：

  1. 结构检查：括号/大括号配平、本地 #include 是否存在、宏重复定义。
  2. 符号检查：非 static 函数定义是否在某个头文件中声明（避免隐式声明）。
  3. 语法检查：用 pycparser 对“纯逻辑 / 低依赖”源文件做 C 语法解析。
     （SDK 头文件用空 stub 替代，条件编译做简化处理。）

注意：这是“尽可能”的验证，不等同于真编译。最终仍需在 MounRiver Studio
中用 riscv-none-embed-gcc 编译一次。
"""

import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.normpath(os.path.join(HERE, "..", "src"))
ROOT = os.path.normpath(os.path.join(HERE, ".."))

# 本次新写的应用层文件（复用的 UsbHid/BleKbd/Vial 为成熟代码，不在此列）
NEW_C = ["Board.c", "Kbd.c", "Keymap.c", "Debounce.c", "Hid.c", "Consumer.c",
         "Adc.c", "Module.c", "Slider.c", "Led.c", "DevMgr.c", "Sleep.c",
         "Flash.c", "AppConfig.c", "Main.c"]
NEW_H = ["BoardConfig.h", "Keycodes.h", "Kbd.h", "Keymap.h", "Debounce.h",
         "Hid.h", "Consumer.h", "Adc.h", "Module.h", "Slider.h", "Led.h",
         "DevMgr.h", "Sleep.h", "Flash.h", "AppConfig.h", "Board.h"]

errors = []
warnings = []


def read(path):
    with open(path, "rb") as f:
        data = f.read()
    for enc in ("utf-8", "gbk", "latin-1"):
        try:
            return data.decode(enc)
        except UnicodeDecodeError:
            continue
    return data.decode("latin-1", errors="replace")


def strip_comments_and_strings(text):
    """去掉注释与字符串字面量，便于括号配平统计。"""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    text = re.sub(r'"(?:\\.|[^"\\])*"', '""', text)
    text = re.sub(r"'(?:\\.|[^'\\])*'", "''", text)
    return text


def check_brackets(name, text):
    t = strip_comments_and_strings(text)
    for op, cl, label in [("{", "}", "大括号"), ("(", ")", "圆括号"), ("[", "]", "方括号")]:
        if t.count(op) != t.count(cl):
            errors.append("%s: %s不配平 (%s=%d, %s=%d)" %
                          (name, label, op, t.count(op), cl, t.count(cl)))


def check_includes(name, text):
    for m in re.finditer(r'#\s*include\s*"([^"]+)"', text):
        inc = m.group(1)
        # 本地头文件应能在 src/ 或 SDK 目录找到
        cands = [
            os.path.join(SRC, inc),
            os.path.join(ROOT, "StdPeriphDriver", "inc", inc),
            os.path.join(ROOT, "RVMSIS", inc),
            os.path.join(ROOT, "BLE_HID", "HAL", "include", inc),
            os.path.join(ROOT, "BLE_HID", "LIB", inc),
            os.path.join(ROOT, "BLE_HID", "Profile", "include", inc),
        ]
        if not any(os.path.exists(c) for c in cands):
            errors.append("%s: 找不到头文件 \"%s\"" % (name, inc))


def check_define_dups():
    """跨文件收集宏定义，报告同名不同值的重复定义。"""
    seen = {}
    for h in NEW_H:
        p = os.path.join(SRC, h)
        if not os.path.exists(p):
            continue
        for line in read(p).splitlines():
            m = re.match(r"\s*#\s*define\s+([A-Za-z_]\w*)\s+(.+?)\s*$", line)
            if not m:
                continue
            macro, val = m.group(1), m.group(2).strip()
            if macro in seen and seen[macro][0] != val:
                warnings.append("宏 %s 重复定义：%s=%r vs %r" %
                                (macro, seen[macro][1], seen[macro][0], val))
            else:
                seen[macro] = (val, h)


def collect_header_prototypes():
    """收集所有头文件里的函数名（宽松匹配，含函数指针参数）。"""
    protos = set()
    alltext = []
    for h in NEW_H:
        p = os.path.join(SRC, h)
        if not os.path.exists(p):
            continue
        text = read(p)
        alltext.append(text)
    joined = "\n".join(alltext)
    for m in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", joined):
        protos.add(m.group(1))
    return protos


def check_function_decls(protos):
    """非 static 函数定义应能在头文件里找到同名声明（宽松）。"""
    for c in NEW_C:
        p = os.path.join(SRC, c)
        if not os.path.exists(p):
            errors.append("缺少源文件 %s" % c)
            continue
        text = strip_comments_and_strings(read(p))
        for m in re.finditer(r"(?m)^[ \t]*(?!static\b)(?:void|uint8_t|uint16_t|uint32_t|int8_t|int16_t|int|uint64_t)\s+\**\s*([A-Za-z_]\w*)\s*\([^;]*?\)\s*\{",
                             text):
            fn = m.group(1)
            if fn in ("main", "TMR0_IRQHandler"):
                continue  # 入口 / 中断向量，无需头文件声明
            if fn not in protos:
                warnings.append("%s: 函数 %s 定义未在头文件声明（可能隐式声明）" % (c, fn))


# ------------------------- pycparser 语法检查 -------------------------

FAKE_TYPES = """
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef unsigned long long uint64_t;
typedef signed char int8_t;
typedef signed short int16_t;
typedef signed int int32_t;
typedef unsigned long uintptr_t;
typedef unsigned int size_t;
"""


class Pre:
    """极简预处理器：递归内联本地头、收集对象宏做文本替换、
    处理 __cplusplus 与 #if 0/1、丢弃其余指令。"""

    def __init__(self, include_dirs, stub_dir):
        self.include_dirs = include_dirs
        self.stub_dir = stub_dir
        self.seen = set()
        self.defines = {}

    def _exact(self, base, inc):
        """大小写精确解析 include 路径（逐段比对目录项）。

        Windows 文件系统大小写不敏感：SDK stub 里的 CONFIG.h 会误命中
        应用层的 Config.h，导致 typedef 被空 stub 吃掉。这里必须按真实
        目录项名精确匹配，不能用 os.path.exists 直接判路径。
        """
        cur = base
        for part in inc.replace("\\", "/").split("/"):
            try:
                if part not in os.listdir(cur):
                    return None
            except OSError:
                return None
            cur = os.path.join(cur, part)
        return cur if os.path.isfile(cur) else None

    def resolve(self, inc):
        # stub 优先
        p = self._exact(self.stub_dir, inc)
        if p:
            return p
        for d in self.include_dirs:
            p = self._exact(d, inc)
            if p:
                return p
        return None

    def expand(self, path, out):
        path = os.path.normpath(path)
        if path in self.seen:
            return
        self.seen.add(path)
        text = read(path)
        # 合并反斜杠续行，避免多行宏被拆散
        text = re.sub(r"\\[ \t]*\r?\n", " ", text)
        lines = text.splitlines()
        skip = 0
        cond_stack = []   # (skip?)
        i = 0
        while i < len(lines):
            line = lines[i]
            s = line.strip()

            if re.match(r"#\s*ifdef\s+__cplusplus", s):
                cond_stack.append(True)   # C 编译时 __cplusplus 未定义，跳过
                skip += 1
                i += 1
                continue
            if re.match(r"#\s*ifndef\s+__cplusplus", s):
                cond_stack.append(False)
                i += 1
                continue
            if re.match(r"#\s*if\s+0\b", s):
                cond_stack.append(True)
                skip += 1
                i += 1
                continue
            if re.match(r"#\s*if\s+1\b", s):
                cond_stack.append(False)
                i += 1
                continue
            if re.match(r"#\s*if\b", s):
                # 其他 #if 一律当作“保留”，避免误删代码
                cond_stack.append(False)
                i += 1
                continue
            if re.match(r"#\s*else\b", s):
                if cond_stack:
                    was = cond_stack.pop()
                    if was:
                        skip -= 1
                    else:
                        skip += 1
                    cond_stack.append(not was)
                i += 1
                continue
            if re.match(r"#\s*endif\b", s):
                if cond_stack:
                    was = cond_stack.pop()
                    if was:
                        skip -= 1
                i += 1
                continue

            if skip > 0:
                i += 1
                continue

            m = re.match(r'#\s*include\s*"([^"]+)"', s)
            if m:
                p = self.resolve(m.group(1))
                if p:
                    self.expand(p, out)
                i += 1
                continue
            if re.match(r'#\s*include\s*<', s):
                # 系统头（stdint/string 等）已由 FAKE_TYPES 覆盖
                i += 1
                continue
            if s.startswith("#"):
                # 收集对象宏（非函数式），供后续文本替换
                md = re.match(r"#\s*define\s+([A-Za-z_]\w*)(\()?\s*(.*)$", s)
                if md and md.group(2) is None:
                    name = md.group(1)
                    val = md.group(3).strip()
                    # 去掉宏值里的行尾注释
                    val = re.sub(r"/\*.*?\*/", " ", val)
                    val = re.sub(r"//.*$", " ", val).strip()
                    if val:
                        self.defines[name] = val
                i += 1
                continue
            out.append(line)
            i += 1


def subst_macros(code, defines):
    """把对象宏做多轮文本替换（不加括号，保持数组维度形如 [4]）。"""
    for _ in range(10):
        changed = False
        for name, val in defines.items():
            if not val:
                continue
            pat = r"\b" + re.escape(name) + r"\b"
            code, n = re.subn(pat, lambda m, v=val: v, code)
            if n:
                changed = True
        if not changed:
            break
    return code


def strip_attribute(code):
    """删除 __attribute__((...))（平衡括号扫描）。"""
    while True:
        i = code.find("__attribute__")
        if i < 0:
            break
        j = code.find("(", i)
        if j < 0:
            break
        depth = 0
        k = j
        while k < len(code):
            if code[k] == "(":
                depth += 1
            elif code[k] == ")":
                depth -= 1
                if depth == 0:
                    break
            k += 1
        code = code[:i] + " " + code[k + 1:]
    return code


def pycparser_check(fname):
    try:
        from pycparser import c_parser
    except Exception as e:  # noqa
        warnings.append("pycparser 不可用，跳过语法检查: %r" % e)
        return

    stub_dir = os.path.join(HERE, "stubs")
    os.makedirs(stub_dir, exist_ok=True)
    # 空 stub，屏蔽 SDK 头
    for s, body in [("CH58x_common.h", "/* stub */\n"),
                    ("CONFIG.h", "#define BLE_MEMHEAP_SIZE 6144\n"),
                    ("HAL.h", "/* stub */\n")]:
        p = os.path.join(stub_dir, s)
        with open(p, "w", encoding="utf-8") as f:
            f.write(body)

    include_dirs = [SRC,
                    os.path.join(ROOT, "StdPeriphDriver", "inc"),
                    os.path.join(ROOT, "RVMSIS"),
                    os.path.join(ROOT, "BLE_HID", "HAL", "include"),
                    os.path.join(ROOT, "BLE_HID", "LIB"),
                    os.path.join(ROOT, "BLE_HID", "Profile", "include")]
    pre = Pre(include_dirs, stub_dir)
    out = []
    pre.expand(os.path.join(SRC, fname), out)
    code = FAKE_TYPES + "\n" + "\n".join(out)

    # 去除 GNU 扩展属性（pycparser 不认）
    code = strip_attribute(code)
    # pycparser 不支持注释，先剥离
    code = re.sub(r"/\*.*?\*/", " ", code, flags=re.S)
    code = re.sub(r"//[^\n]*", " ", code)
    # 对象宏替换，使数组维度变成常量
    code = subst_macros(code, pre.defines)

    parser = c_parser.CParser()
    try:
        parser.parse(code, filename=fname)
        print("  [语法OK] %s" % fname)
    except Exception as e:  # noqa
        errors.append("pycparser 语法错误 %s: %s" % (fname, e))


def check_keymap_shape():
    """校验 Keymap.c 的默认键图：4 层 × 5 行，每行 19 列。"""
    p = os.path.join(SRC, "Keymap.c")
    if not os.path.exists(p):
        errors.append("缺少 Keymap.c，无法校验键图")
        return
    text = strip_comments_and_strings(read(p))
    # 提取所有最内层 { ... }（不含嵌套大括号）
    rows = []
    for m in re.finditer(r"\{([^{}]*)\}", text):
        body = m.group(1).strip()
        # 键图每行首项可能是普通键、LSFT(组合键) 或 MO(层键)
        if body.startswith(("KC_", "LSFT(", "MO(", "TG(", "TO(", "DF(")):
            n = body.count(",") + 1
            rows.append(n)
    expect_rows = 4 * 5   # LAYER_COUNT * ROW_TOTAL
    expect_cols = 19      # COL_TOTAL
    if len(rows) != expect_rows:
        errors.append("键图行数异常：期望 %d 行，实际 %d 行" % (expect_rows, len(rows)))
    bad = [(i, n) for i, n in enumerate(rows) if n != expect_cols]
    if bad:
        errors.append("键图列数异常（期望每行 %d 项）：%s" % (expect_cols, bad[:8]))
    if not bad and len(rows) == expect_rows:
        print("  键图形状 OK：%d 层 × 5 行 × %d 列" % (len(rows) // 5, expect_cols))


def main():
    print("=== 1. 结构检查 ===")
    for name in NEW_H + NEW_C:
        p = os.path.join(SRC, name)
        if not os.path.exists(p):
            errors.append("缺少文件 %s" % name)
            continue
        text = read(p)
        check_brackets(name, text)
        check_includes(name, text)

    print("=== 2. 宏重复定义检查 ===")
    check_define_dups()

    print("=== 3. 函数声明一致性检查 ===")
    protos = collect_header_prototypes()
    check_function_decls(protos)

    print("=== 4. pycparser C 语法检查 ===")
    # 全部新写应用层源文件（Main.c 单独处理见下）
    for f in ["Debounce.c", "Consumer.c", "Hid.c", "Flash.c", "Keymap.c",
              "Board.c", "Adc.c", "Module.c", "Slider.c", "Led.c",
              "DevMgr.c", "Sleep.c", "Kbd.c", "AppConfig.c", "Main.c"]:
        pycparser_check(f)

    print("=== 5. 键图数据形状检查 ===")
    check_keymap_shape()

    print()
    if errors:
        print("!!! 错误 %d 项：" % len(errors))
        for e in errors:
            print("  [E] " + e)
    if warnings:
        print("警告 %d 项：" % len(warnings))
        for w in warnings:
            print("  [W] " + w)
    if not errors:
        print("结构/语法检查通过（%d 项警告）" % len(warnings))
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())
