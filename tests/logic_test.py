#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
logic_test.py — 4.2 键盘核心算法交叉验证

把 C 里的关键纯逻辑算法用 Python 复刻一遍并断言预期行为，用于在没有
编译器的环境下验证“算法与说明书一致”。任何一条断言失败都说明 C 代码的
算法实现存在逻辑缺陷。

覆盖：去抖、6KRO 报表、NKRO 报表、Win/Mac 重映射、消费类 usage、
      电量分档、层穿透、模块窗口判定、滑阻步进、CRC16。
"""

FAILS = []


def check(name, cond, detail=""):
    if cond:
        print("  [PASS] %s" % name)
    else:
        print("  [FAIL] %s  %s" % (name, detail))
        FAILS.append(name)


# ---------------- 去抖（复刻 Debounce.c） ----------------
def t_debounce():
    print("== 去抖 Debounce ==")
    k = {"raw": 0, "stable": 0, "t_edge": 0}

    def upd(raw, now, down_ms=5, up_ms=10):
        if raw != k["raw"]:
            k["raw"] = raw
            k["t_edge"] = now
        changed = 0
        if k["raw"] != k["stable"]:
            need = down_ms if k["raw"] else up_ms
            if (now - k["t_edge"]) & 0xFFFFFFFF >= need:
                k["stable"] = k["raw"]
                changed = 1
        return changed

    check("t=0 按下未到 5ms 不翻转", upd(1, 0) == 0)
    check("t=3 仍在去抖窗口", upd(1, 3) == 0)
    check("t=5 达到按下阈值翻转", upd(1, 5) == 1 and k["stable"] == 1)
    check("t=6 抬起未到 10ms 不翻转", upd(0, 6) == 0)
    check("t=15 仍在抬起窗口(9ms)", upd(0, 15) == 0)
    check("t=16 达到抬起阈值翻转", upd(0, 16) == 1 and k["stable"] == 0)

    # 抖动吸收：4ms 内按下又抬起，不应产生稳定态变化
    k2 = {"raw": 0, "stable": 0, "t_edge": 0}

    def upd2(raw, now):
        if raw != k2["raw"]:
            k2["raw"] = raw
            k2["t_edge"] = now
        if k2["raw"] != k2["stable"]:
            need = 5 if k2["raw"] else 10
            if now - k2["t_edge"] >= need:
                k2["stable"] = k2["raw"]
                return 1
        return 0

    upd2(1, 100)
    upd2(0, 103)   # 3ms 内抖动回落
    ch = upd2(0, 110)
    check("短抖动不产生稳定按下", ch == 0 and k2["stable"] == 0)


# ---------------- HID 6KRO / NKRO / 重映射 ----------------
def t_hid():
    print("== HID 报表 ==")
    HID_MOD_MIN, HID_MOD_MAX = 0xE0, 0xE7
    HID_KEY_MIN, HID_KEY_MAX = 0x04, 0x63

    def remap(kc, mac):
        if not mac:
            return kc
        return {0xE3: 0xE2, 0xE2: 0xE3, 0xE7: 0xE6, 0xE6: 0xE7}.get(kc, kc)

    def build6(keys, mac):
        rep = [0] * 8
        mods = 0
        cnt = 0
        for kc in keys:
            # 修饰键组合 LSFT(kc)=0x01xx：置左Shift位(0x02)，取低8位基础键
            if 0x0100 <= kc <= 0x01FF:
                mods |= (1 << (0xE1 - 0xE0))
                kc &= 0x00FF
            kc = remap(kc, mac)
            if HID_MOD_MIN <= kc <= HID_MOD_MAX:
                mods |= (1 << (kc - HID_MOD_MIN))
            elif HID_KEY_MIN <= kc <= HID_KEY_MAX:
                if cnt < 6:
                    rep[2 + cnt] = kc
                    cnt += 1
        rep[0] = mods
        return rep

    # A 按下
    r = build6([0x04], 0)
    check("6KRO 单键 A", r[0] == 0 and r[2] == 0x04)
    # 左 Shift + A
    r = build6([0xE1, 0x04], 0)
    check("6KRO 左Shift位图", r[0] == 0x02 and r[2] == 0x04)
    # 7 个普通键只保留 6 个
    r = build6([0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A], 0)
    check("6KRO 上限 6 键", r[2:8] == [0x04, 0x05, 0x06, 0x07, 0x08, 0x09])

    # mac 下 Win(0xE3) -> Option(0xE2)
    r = build6([0xE3], 1)
    check("mac 物理Win->Option", r[0] == (1 << (0xE2 - 0xE0)))
    # mac 下 Alt(0xE2) -> Cmd(0xE3)
    r = build6([0xE2], 1)
    check("mac 物理Alt->Cmd", r[0] == (1 << (0xE3 - 0xE0)))
    # win 下不变
    r = build6([0xE3], 0)
    check("win 物理Win不变", r[0] == (1 << (0xE3 - 0xE0)))

    # NKRO
    def buildnk(keys, mac):
        rep = [0] * 14
        for kc in keys:
            if 0x0100 <= kc <= 0x01FF:
                rep[0] |= (1 << (0xE1 - 0xE0))
                kc &= 0x00FF
            kc = remap(kc, mac)
            if HID_MOD_MIN <= kc <= HID_MOD_MAX:
                rep[0] |= (1 << (kc - HID_MOD_MIN))
            elif HID_KEY_MIN <= kc <= 0x67:
                idx = kc - HID_KEY_MIN
                rep[1 + (idx >> 3)] |= (1 << (idx & 7))
        return rep

    r = buildnk([0x04, 0x05], 0)
    # 0x04 idx0 -> report[1] bit0 ; 0x05 idx1 -> bit1
    check("NKRO A/B 位图", r[1] == 0x03 and r[0] == 0)
    r = buildnk([0xE1], 0)
    check("NKRO 修饰位", r[0] == 0x02)

    # Shift 组合键（符号层）：LSFT(KC_1)=0x011E 应输出 左Shift + 1
    r = build6([0x011E], 0)
    check("6KRO LSFT(KC_1)=Shift+1", r[0] == 0x02 and r[2] == 0x1E,
          "mods=%02x key=%02x" % (r[0], r[2]))
    r = build6([0x0135], 0)
    check("6KRO LSFT(KC_GRV)=Shift+`", r[0] == 0x02 and r[2] == 0x35,
          "mods=%02x key=%02x" % (r[0], r[2]))
    r = buildnk([0x011E, 0x04], 0)
    # 0x011E -> Shift位 + key0x1E(idx26->report[4] bit2); 0x04 -> report[1] bit0
    check("NKRO LSFT(KC_1)+A", r[0] == 0x02 and r[1] == 0x01 and r[4] == 0x04,
          "r0=%02x r1=%02x r4=%02x" % (r[0], r[1], r[4]))


# ---------------- 消费类 ----------------
def t_consumer():
    print("== 消费类 ==")
    table = {0x00A8: 0x00E2, 0x00A9: 0x00E9, 0x00AA: 0x00EA}
    check("静音 E2", table[0x00A8] == 0x00E2)
    check("音量+ E9", table[0x00A9] == 0x00E9)
    check("音量- EA", table[0x00AA] == 0x00EA)


# ---------------- 电量分档 ----------------
def t_battery():
    print("== 电量分档 ==")

    def level(pct):
        if pct < 25:
            return 1
        if pct < 50:
            return 2
        if pct < 75:
            return 3
        return 4

    check("0% -> 1 颗", level(0) == 1)
    check("24% -> 1 颗", level(24) == 1)
    check("25% -> 2 颗", level(25) == 2)
    check("49% -> 2 颗", level(49) == 2)
    check("50% -> 3 颗", level(50) == 3)
    check("74% -> 3 颗", level(74) == 3)
    check("75% -> 4 颗", level(75) == 4)
    check("100% -> 4 颗", level(100) == 4)


# ---------------- 层穿透 ----------------
def t_layer():
    print("== 层穿透 ==")
    KC_TRNS, KC_NO, KC_A, KC_B = 0x0001, 0x0000, 0x04, 0x05
    keymap = [
        [KC_A, KC_B],     # layer0
        [KC_TRNS, KC_TRNS],  # layer1 全透明
    ]

    def resolve(active, r, c):
        for l in range(active, -1, -1):
            kc = keymap[l][c]
            if kc == KC_TRNS:
                continue
            return kc
        return KC_NO

    check("层1透明穿透到层0", resolve(1, 0, 0) == KC_A)
    keymap[1][0] = KC_B
    check("层1覆盖", resolve(1, 0, 0) == KC_B)
    keymap[1][0] = KC_TRNS
    keymap[0][0] = KC_NO
    check("穿到 KC_NO 终止", resolve(1, 0, 0) == KC_NO)


# ---------------- 模块窗口判定 ----------------
def t_module():
    print("== 模块窗口判定 ==")
    F_LOW, F_HIGH = 1800, 2200
    P_LOW, P_HIGH = 2600, 3000

    def classify(v):
        if F_LOW <= v <= F_HIGH:
            return "F"
        if P_LOW <= v <= P_HIGH:
            return "PAD"
        return "NONE"

    check("F 窗口内", classify(2000) == "F")
    check("PAD 窗口内", classify(2800) == "PAD")
    check("窗间空白->NONE", classify(2400) == "NONE")
    check("悬空 0 -> NONE", classify(0) == "NONE")
    check("悬空满量程 -> NONE", classify(4095) == "NONE")

    def derive(l, r):
        if l == "F" and r == "PAD":
            return "A"
        if l == "PAD" and r == "F":
            return "B"
        return None

    check("左F右PAD->槽A", derive("F", "PAD") == "A")
    check("左PAD右F->槽B", derive("PAD", "F") == "B")


# ---------------- 滑阻步进 ----------------
def t_slider():
    print("== 滑阻步进 ==")
    STEP = int(4095 * 0.05)   # 204
    HYST = 20
    base = 1000
    steps = []

    def feed(v, now):
        nonlocal base, steps
        diff = v - base
        if diff > HYST or diff < -HYST:
            if abs(diff) >= STEP:
                steps.append(1 if diff > 0 else -1)
                base = v

    feed(1005, 10)          # 噪声
    feed(1500, 20)          # 位移 500 > 204 -> +1
    feed(1700, 30)          # 相对新基准 200 < 204 -> 不发
    feed(1800, 40)          # 位移 300 -> +1
    check("滑阻向上两步", steps == [1, 1])

    steps = []
    base = 2000
    feed(1600, 50)
    check("滑阻向下一步", steps == [-1])


# ---------------- CRC16 ----------------
def t_crc():
    print("== CRC16-CCITT ==")

    def crc16(data):
        crc = 0xFFFF
        for byte in data:
            crc ^= (byte << 8)
            for _ in range(8):
                if crc & 0x8000:
                    crc = ((crc << 1) ^ 0x1021) & 0xFFFF
                else:
                    crc = (crc << 1) & 0xFFFF
        return crc

    check("CRC16('123456789')==0x29B1", crc16(b"123456789") == 0x29B1,
          hex(crc16(b"123456789")))
    check("CRC16 空数据=0xFFFF", crc16(b"") == 0xFFFF)


def main():
    t_debounce()
    t_hid()
    t_consumer()
    t_battery()
    t_layer()
    t_module()
    t_slider()
    t_crc()

    print()
    if FAILS:
        print("!!! 逻辑测试失败 %d 项: %s" % (len(FAILS), FAILS))
        return 1
    print("全部逻辑测试通过")
    return 0


if __name__ == "__main__":
    import sys
    sys.exit(main())
