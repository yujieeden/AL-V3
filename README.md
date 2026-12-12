# 4.2 键盘固件工程（CH583）

依据《键盘设计说明 v4.2》与《键盘层.docx》搭建的固件框架，参考 `AL_PAD17`
的分层组织方式，主控 **CH583（QFN48）**。

- 版本：`4.2.0-framework`
- 定位：**可编译的骨架 + 完整数据通路**。硬件相关全部集中在 `src/BoardConfig.h`，
  待硬件冻结后只改这一个文件回填。
- 现状：语法检查 / 符号检查 / 逻辑交叉验证三层均通过；最终产物仍需在
  MounRiver Studio（`riscv-none-embed-gcc`）里真机编译 + 上板验证。

---

## 一、目录结构

```
FW_V42/
├── src/                    应用层（本工程自己写的部分）
│   ├── BoardConfig.h       ★ 全板配置中心：引脚/尺寸/时序/阈值/假设清单
│   ├── Main.c              入口：初始化顺序 + USB/BLE 仲裁 + 主循环
│   ├── Board.h/.c          驱动层：行列引脚操作、列映射、调试串口
│   ├── Kbd.h/.c            核心层：矩阵扫描、去抖、层解析、报表生成与上报
│   ├── Keymap.h/.c         键图数据：4 层 × 5 行 × 19 列 × A/B 槽位
│   ├── Keycodes.h          键码空间（QMK 风格 16bit）
│   ├── Debounce.h/.c       去抖算法（纯逻辑，无硬件依赖）
│   ├── Hid.h/.c            报表打包：6KRO / NKRO + Win/Mac 修饰键重映射
│   ├── Consumer.h/.c       消费类 HID（音量/静音）通道
│   ├── Adc.h/.c            ADC 采样封装（位置识别 / 滑阻 / 电量）
│   ├── Module.h/.c         磁吸模块识别 + 布局槽位判定（A/B）
│   ├── Slider.h/.c         滑阻步进判定（带限速与静止重基准）
│   ├── Led.h/.c            5 颗灯（4 电量分档 + LED5 CapsLk）+ STAT 三态
│   ├── DevMgr.h/.c         7 状态设备状态机
│   ├── Sleep.h/.c          空闲睡眠与唤醒序列
│   ├── Flash.h/.c          配置持久化（A/B 双页乒乓 + CRC16）
│   ├── UsbHid.h/.c         USB HID 传输层（复用 AL_PAD17）
│   ├── BleKbd.h/.c         BLE HID 传输层（复用 AL_PAD17）
│   └── Vial.h/.c/.json     在线改键协议（复用 AL_PAD17）
├── StdPeriphDriver/        WCH 标准外设库 + libISP583.a
├── RVMSIS/                 RISC-V 内核支持（core_riscv）
├── Startup/                CH583 启动汇编
├── Ld/                     链接脚本
├── BLE_HID/                BLE 协议栈（HAL / Profile / libCH58xBLE.a）
├── makefile.defs           CDT 构建补丁（沿用 AL_PAD17）
├── tests/                  PC 侧验证脚本（不参与固件编译）
│   ├── syntax_check.py     结构 + 预处理 + pycparser 语法检查
│   ├── symbol_check.py     传输层契约 / SDK API / 调用点 / 声明实现 / extern
│   ├── logic_test.py       去抖、报表、层穿透、模块窗口、滑阻、CRC 的逻辑对拍
│   └── stubs/              预处理用的最小桩头文件
└── docs/design.md          接口表、引脚表、信号流、状态机、假设清单
```

---

## 二、模块分层

| 层 | 模块 | 职责 | 允许依赖 |
|---|---|---|---|
| 配置 | `BoardConfig.h` | 引脚/尺寸/时序/阈值唯一真相源 | 无 |
| 驱动 | `Board` | 行列电平、列映射、延时、串口日志 | SDK |
| 驱动 | `Adc` | ADC 单次采样 + 多点平均 | SDK |
| 算法 | `Debounce` `Hid` `Consumer` | 纯函数，无硬件依赖，可在 PC 上测 | 无 |
| 核心 | `Kbd` | 扫描 → 去抖 → 事件 → 层 → 报表 → 上报 | Board / Keymap / Hid / Consumer |
| 数据 | `Keymap` | 键图数组 + 层穿透 + 布局槽位 | Keycodes |
| 功能 | `Module` `Slider` `Led` `Sleep` `Flash` `DevMgr` | 各自独立的周期任务 | Adc / Kbd / Board |
| 传输 | `UsbHid` `BleKbd` `Vial` | 复用 AL_PAD17，只认 `Kbd.h` 的 `KB_*` 契约 | 核心层 |

**契约要点**：`src/Kbd.h` 对外保持与 AL_PAD17 一致的 `KB_Report / KB_ReportSent /
KB_LED_State / KB_Ble_Connected / KB_Tick / KB_SetSendFunc` 等符号。传输层因此
零改动，换核心实现不影响 USB/BLE/Vial。

---

## 三、初始化流程

`main()` 的顺序（`src/Main.c`）：

1. `SetSysClock(CLK_SOURCE_PLL_60MHz)` —— 60MHz 主频
2. `Board_DebugInit()` —— UART1 重映射到 PB12/PB13，115200，打版本号
3. `Flash_Init()` / `Adc_Init()` —— 配置区校验、ADC 通道初始化
4. `Keymap_Init()` → `Vial_Init()` → `KeyboardInit()` —— 键图、改键协议、矩阵扫描
5. `Module_Init()` / `Slider_Init()` / `Led_Init()` / `DevMgr_Init()` / `Sleep_Init()`
6. `Led_ShowBattery()` —— 上电电量提示
7. `ModeSelect()` —— **USB 优先**：`UsbHid_Init()` 探测真主机 → USB；否则 `UsbHid_Exit()` 转 BLE
8. BLE 分支：`CH58X_BLEInit()` → `HAL_Init()` → `BleKbd_Init()` → 循环
   `BleKbd_Process()`（TMOS 内部驱动 `KB_Task`）+ 周期任务
9. USB 分支：循环 `KB_Task()` + `Vial_Task()` + 周期任务，1ms 一圈

`KeyboardInit()` 内部：`Board_MatrixInit()` 配好行列 → `TMR0` 配 1ms 周期中断
（`FREQ_SYS/1000`，`TMR0_3_IT_CYC_END`）→ 优先级 `0xF0` → 开中断。
**扫描在中断里跑，上报在主循环里跑**：中断只做「读矩阵 + 去抖 + 入队」，避免在
ISR 里做报表打包和 USB/BLE 发送。

---

## 四、数据流

```
行驱动 PB0..PB4 轮流拉低
        │  ROW_SETTLE_US = 50us
        ▼
列读取 PA0..PA10 / PB16..PB19 / PB8,PB9,PB20,PB21  → 19 位逻辑列图
        ▼
Debounce_Update()  按下 5ms / 抬起 10ms  → 稳定态变化才入队
        ▼
事件队列 s_evt[16]（ISR 单生产者 / 主循环单消费者）
        ▼
KB_Task(): 消费事件(TG/TO/DF/自定义键) → 每帧全量重建瞬时层(MO)
        → Keymap 层穿透取键码 → Hid_Build6KRO/NKRO(含 Win/Mac 重映射)
        → 与 KB_ReportSent 比较，变化或 100ms 保活才发
        ▼
KB_SetSendFunc 注册的发送函数  →  USB EP / BLE HID Notify
        ▼
消费类键（音量/静音）走独立通道 Consumer_BuildReport
```

**为什么每帧全量重建瞬时层**：`MO()` 是按住生效，若用增量维护层掩码，一旦
漏掉抬起事件（去抖抖动、换图、断连）层就会卡住。每帧从 base 层重新叠一遍
当前按住的 MO 键，天然不会卡层，代价是一次 5×19 的遍历——1kHz 下毫无压力。

---

## 五、关键时序参数

| 参数 | 值 | 位置 | 依据 |
|---|---|---|---|
| 扫描频率 | 1kHz（1ms/帧） | `SCAN_RATE_HZ` | 附录参数表 |
| 行稳定等待 | 50us | `ROW_SETTLE_US` | 说明书 4.1 |
| 按下去抖 | 5ms | `DEBOUNCE_DOWN_MS` | 说明书 4.1 |
| 抬起去抖 | 10ms | `DEBOUNCE_UP_MS` | 吸收磁吸触点瞬断 |
| 位置识别采样 | 10ms | `ADC_POS_PERIOD_MS` | 说明书 4.2 |
| 滑阻采样 | 10ms（100Hz） | `ADC_SLIDER_PERIOD_MS` | 说明书 4.8 |
| 电量采样 | 1s | `ADC_BAT_PERIOD_MS` | 说明书 4.9 |
| 滑阻步进阈值 | 5% 行程 | `SLIDER_STEP_PCT` | 说明书 4.8 |
| 滑阻限速 | 20 步/秒 | `SLIDER_RATE_LIMIT_HZ` | 防误触连发 |
| 空闲睡眠 | 5 分钟 | `IDLE_SLEEP_TIMEOUT_MS` | 说明书 4.7 |

---

## 六、编译方法

本机没有 RISC-V 工具链，`tests/` 里的脚本只是**编译前**的静态防线，不能替代
真实编译。

**MounRiver Studio（推荐）**

工程文件已就位（由 `AL_PAD17` 的工程壳复制改造，见下表），直接用 MRS 打开
`FW_V42/FW_V42.wvproj` 或把 `FW_V42` 目录 Import 进 workspace 即可。

| 文件 | 作用 |
|---|---|
| `FW_V42.wvproj` | MRS 工程配置（工程名 / 产物名 / 排除资源） |
| `.project`、`.cproject` | Eclipse CDT 工程描述与构建配置（`buildPath` 指向 `FW_V42/obj`） |
| `obj/makefile`、`objects.mk`、`sources.mk` | CDT 自动生成的构建入口，产物 `obj/FW_V42.elf` |
| `obj/*/subdir.mk` | 六个源码子目录各自的 `C_SRCS` / `C_DEPS` / `OBJS` 与编译命令 |
| `makefile.defs`、`Ld/Link.ld` | 用户构建钩子与链接脚本；已删掉 AL_PAD17 专属的 `I2cDev.c`/`Tca9535.c` 补丁 |

配置要点（已写入工程，无需手填）：

- 编译源文件共 41 个 C + 1 个汇编（`Startup/startup_CH583.S`）；
  其中 `src/` 18 个（含 `AppConfig.c` 与复用的 `UsbHid.c`/`BleKbd.c`/`Vial.c`）。
- `StdPeriphDriver` 只纳入 14 个驱动；`.cproject` 的 `excluding` 与
  `.wvproj` 的 `excludeResources` 排除了另外 10 个未用外设驱动，别删这两处配置。
- 头文件搜索路径：`src`、`StdPeriphDriver/inc`、`RVMSIS`、
  `BLE_HID/HAL/include`、`BLE_HID/LIB`、`BLE_HID/Profile/include`，
  全部指向 `d:/keyboard/new_V3/FW_V42/...`。
- 链接库 `StdPeriphDriver/libISP583.a` 与 `BLE_HID/LIB/libCH58xBLE.a`，
  目标芯片 **CH583**，优化 `-Os`，`-march=rv32imac -mabi=ilp32`。
- `makefile.defs` 由 `obj/makefile` 以 `-include` 引入、CDT 不会覆盖。里面两段
  BLE_HID 补源补丁靠 `MAKEFILE_LIST` 自失效（我们的 `obj/` 已生成对应 `subdir.mk`，
  所以都不生效）；第三段 AL_PAD17 CENTER 板的 `I2cDev.c`/`Tca9535.c` 补丁已删除 ——
  本板是 5×19 直连矩阵，没有这两个文件，留着会报
  `No rule to make target '../src/I2cDev.c'`。
- **命名约束**：`src/` 下不要出现 `Config.h` / `config.h` 或任何只与
  `BLE_HID/HAL/include/config.h` 大小写不同的文件。Windows 大小写不敏感 +
  引号 include 先查当前目录 + `-I".../src"` 排在 SDK 头之前，会让它抢掉
  WCH 的 `CONFIG.h`，导致 `CH58xBLE_LIB.h` 不被引入、满屏
  `unknown type name 'tmosTaskID' / 'bStatus_t'`。应用层的持久化配置模块
  因此命名为 `AppConfig.h/.c`，guard 为 `__APPCONFIG_H`（SDK 是 `__CONFIG_H`）。

若把工程挪到别的路径，需要同步改 `obj/makefile` 和各 `subdir.mk` 里写死的
`d:/keyboard/new_V3/FW_V42` 绝对路径；MRS 里执行一次 Project → Clean 会按
`.cproject` 重新生成这些文件。

**命令行**

`obj/makefile` 已完整，装好 RISC-V 工具链后 `make -C obj` 即可；
本机目前既没有 `make` 也没有 `riscv-none-embed-gcc`，所以下面静态检查仍是
编译前的唯一防线。

---

## 七、验证方式

三层验证，全部可在无工具链的机器上跑：

```bash
cd FW_V42
python tests/syntax_check.py     # 结构 + 宏展开 + pycparser 语法 + 键图形状
python tests/symbol_check.py     # A~E 五段符号级核对
python tests/logic_test.py       # 纯逻辑对拍（去抖/报表/层/滑阻/CRC…）
```

当前结果：

| 检查 | 内容 | 结果 |
|---|---|---|
| `syntax_check` | 14 个 C 文件语法、括号配平、include 存在性、键图 4×5×19 | 通过（0 警告） |
| `symbol_check` A | 传输层需要的 13 个 `KB_*` 是否齐全 | 通过 |
| `symbol_check` B | 31 个 SDK 调用是否在头文件中真实存在 | 通过 |
| `symbol_check` C | 329 个调用点是否全部可解析（本地定义 ∪ SDK ∪ 宏 ∪ 函数指针） | 通过 |
| `symbol_check` D | 98 个对外声明是否都有实现（防 undefined reference） | 通过 |
| `symbol_check` E | 13 个 `extern` 变量是否有定义实体 | 通过 |
| `logic_test` | 43 项逻辑断言（含 3 项 `LSFT()` 符号层组合） | 全部 PASS |

这五段覆盖的是「编译期语法」和「链接期符号」两类最容易翻车的问题，
**不覆盖**：中断时序、ADC 实际噪声、USB 枚举、BLE 配对、低功耗电流。
这些必须上板测，见 `docs/design.md` 的测试用例表。

---

## 八、引脚裁定与待确认项

与 `src/BoardConfig.h` 末尾清单一致。说明书自身前后不一致导致的引脚冲突，
已按《原理图信号说明_V1.0.md》第 4 节「建议的最小改动集」与
《固件审查报告_V1.0.md》1.1/4.3 裁定：

| 项 | 已按原理图裁定 |
|---|---|
| 矩阵列 | 本地 15 列 `COL1..COL15` + 一组共享模块列 `MOD_COL1..4` = 19，19 项跨 GPIOA/B 映射表见 `COL_PIN_MAP_INIT` |
| ADC | `A_BAT`=PA4/AIN0、`A_SL`=PA9/AIN13；删除左右 ID 通道（PA12–PA15 实为列线） |
| 电量换算 | `Adc_ReadBatteryMv()` 含 ×3/2 分压还原 |
| 指示灯 | 5 颗 PB5/PB6/PB7/PA10/PB18；前 4 颗电量分档、第 5 颗 CapsLk |
| 充电状态 | `STAT`=PB19 上拉输入 + 2Hz 三态判据 |
| 电源开关 | 原理图无 MCU 可读开关，`SW_PIN` 删除，`Board_ReadSwitch()` 恒返回 0 |
| Vial 定义 | `vial.json` / `VialDef.h` 已按 5×19 生成 |

**仍待硬件裁定（Q1–Q21，详见审查报告 5.2）**：Q1 主控 CH582M/CH583、
Q2/Q15 完整行列—按键对照表、Q4 `V_ID` 断链、Q5/Q21 滑阻接法与 `3V3_EXT` 带载、
Q7 J2/J3 同名并联与侧别、Q14 上拉/二极管兼容性、Q20 唤醒源与深睡时序。
相关功能保留编译开关或占位实现，未写成量产逻辑。

**换硬件只改 `BoardConfig.h`**，`Board.c` 的列映射表和 `Keymap.c` 的键图数组
跟着宏走，其他模块不动。

---

## 九、与 AL_PAD17 的关系

| 类别 | 文件 | 处理 |
|---|---|---|
| 芯片运行必需 | `StdPeriphDriver/` `RVMSIS/` `Startup/` `Ld/` `BLE_HID/` `makefile.defs` | 原样复制 |
| 成熟协议层 | `UsbHid.*` `BleKbd.*` `Vial.*` `VialDef.h` `vial.json` | 原样复制，靠 `Kbd.h` 契约对齐 |
| 核心应用层 | `Kbd.*` `Keymap.*` `Board.*` `Main.c` 等 | **重写**（AL_PAD17 是 5×14 + TCA9535 方案，本板是 5×19 直连） |

`Kbd.h` 里保留 `#define KB_MATRIX_TCA9535 1` 是为了复用 `Vial.c` 的默认键图
分支（C 语言部分初始化会把多余元素补 0），这样不用动 Vial 源码。
`VialDef.h` 已按 5×19 重新生成；内置默认键图仍为 5×14 草案，待 Q2/Q15
配列冻结后生成完整版（审查报告 1.4-2）。

---

## 十、后续里程碑

- **M1** 硬件引脚冻结 → 回填 `BoardConfig.h` 的 A1–A8，跑通行列扫描
- **M2** 键图与层：核对 `Keymap.c` 坐标，验证 Fn / 符号 / 功能三层
- **M3** 模块识别：实测左右 ID 分压，定 `ADC_TH_F/PAD` 窗口，验证 A/B 槽位热插拔
- **M4** 滑阻：标定行程，确认步进手感与限速
- **M5** 双模：USB 枚举 / BLE 配对 / 回连 / 切换稳定性
- **M6** 低功耗与量产：睡眠电流、电量曲线、产测串口指令
