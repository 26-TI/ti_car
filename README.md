# ti_car

TI **MSPM0G3519**（Cortex-M0+，LQFP-64 PM）车辆控制板工程：FreeRTOS + M0BSP 板级库 + TI SysConfig 生成代码，
一套 CMake presets 同时支持 **Linux / Windows** 的编译、烧录、调试。

---

## 1. 目录结构

```
ti_car/
├─ CMakeLists.txt              构建入口（CMake ≥ 3.27 + Ninja）
├─ CMakePresets.json           Debug / Release / RelWithDebInfo（产物 build/<preset>/）
├─ mspm0g351x_base.cmake       MSPM0 工具链/编译/链接集中配置（SDK 路径三级回退）
├─ sysconfig/                  SysConfig 工程：*.syscfg + 生成代码（唯一外设配置源）
├─ middlewares/
│  ├─ FreeRTOS/                直接放置，非 submodule
│  └─ M0BSP/                   git submodule → https://github.com/Rh-i/M0BSP.git
├─ user/                       宿主（目录名对齐 ICBSP：全部小写）
│  ├─ board/                   板级：board_cfg / board_irq / FreeRTOSConfig.h
│  │                           / sysmem.c
│  ├─ module/                  模块层：module_init（用户业务模块入口）
│  ├─ app/                     main.cpp + app_init()（默认只创建系统任务）
│  │  └─ task/                业务任务，各自时序/音型/地址配置写在本文件顶部
│  └─ docs/                    迁移映射 / 实施记录 / SysConfig 说明
├─ tool/                      宿主工具：烧录/OpenOCD、SVD、SysConfig GUI 生成脚本
├─ .vscode/                    tasks / launch / settings（含 Task Button）
└─ example/                   迁移时的参考工程（已在 .gitignore 排除，不随仓库提交）
```

### 分层

```
user/app                          业务任务（app_init 创建）
    ↑
user/module                       用户模块（业务组合扩展入口；库内对象初始化在 board）
    ↑
middlewares/M0BSP/code/tasks       系统任务（cpu_monitor）
    ↑
middlewares/M0BSP/code/device      器件（oled / track / ins / gyro / motor / buzzer / key / encoder_wheel）
    ↑
middlewares/M0BSP/code/service     服务（format 格式化输出 / system 状态与故障记录）
    ↑
middlewares/M0BSP/code/bsp         驱动（uart / pwm / qei / can / i2c / gpio / gpio_exti / encoder_exti）
    ↑
middlewares/M0BSP/code/algorithm   算法（pid）
```

**库内不出现任何 SysConfig 实例名**：实例名只写在 `user/board/board_cfg.cpp` 与 `board_irq.cpp`。
分层约定靠 include 方向保证（上层包含下层，反向不允许）。

---

## 2. 环境要求

| 组件 | Linux | Windows |
| --- | --- | --- |
| 编译 | `arm-none-eabi-gcc/g++`（本机 15.2.rel1） | 同（TI 提供的 GCC 或 ARM GNU Toolchain） |
| 构建 | CMake ≥ 3.27、Ninja | 同 |
| SDK | MSPM0 SDK **2.10.00.04** | 同 |
| SysConfig | **1.27.0**（与 `.syscfg` 的 `@versions` 一致） | 同 |
| 烧录/调试 | SEGGER J-Link（推荐）、OpenOCD（可选） | J-Link / OpenOCD |
| VS Code 扩展 | CMake Tools、Cortex-Debug、clangd、VsCodeTaskButtons | 同 |

SDK / SysConfig 路径不必改文件，三种方式任选：

1. `cmake --preset Debug -DMSPM0_SDK_PATH=/path/to/sdk`
2. 环境变量 `MSPM0_SDK_ROOT`（SysConfig 用 `TI_SYSCONFIG_DIR`）
3. 不改：使用平台默认路径
   - Linux：`~/ti/mspm0_sdk_2_10_00_04`、`~/ti/sysconfig_1.27.0`
   - Windows：`C:/ti/mspm0_sdk_2_10_00_04`、`D:\CCS\sysconfig`

---

## 3. 首次获取与配置

```bash
git clone <本仓库> && cd ti_car
git submodule update --init --recursive      # 拉取 middlewares/M0BSP
```

## 4. 编译

Linux / Windows 命令相同：

```bash
cmake --preset Debug
cmake --build --preset Debug
```

产物：`build/Debug/ti_car.elf`，链接时会打印内存占用（`memory.map` 同目录）。

VS Code 里直接按 **`[🔨 编译]`** 按钮，或 `Ctrl+Shift+B`。

> 打开工程时请把 **`ti_car/` 目录本身**作为工作区文件夹，
> 否则 `.vscode/tasks.json` 与 Task Button 不会生效。

---

## 5. SysConfig

- 配置文件：`sysconfig/MSPM0G3519_CAR.syscfg`，生成物 `sysconfig/ti_msp_dl_config.{c,h}`、`device*.lds` 等。
- **VS Code Task Button `[⚙️ SysConfig]`**：打开图形化 SysConfig；关闭窗口后自动运行 CLI，把生成物写回 `sysconfig/`。
  若 GUI 没有自动打开工程文件，用 `File → Open` 选择 `sysconfig/MSPM0G3519_CAR.syscfg`。
- **`[🧩 生成配置]`**：只跑 CLI 重新生成，不打开 GUI（适合只改了 `.syscfg` 文本的情况）。
- 路径可用环境变量覆盖：`TI_SYSCONFIG_DIR`（SysConfig 安装目录）、`MSPM0_SDK_ROOT`（SDK 根目录）；
  脚本本体是 `tool/SysConfig_open_and_generate.sh`。
- 生成代码直接覆盖到 `sysconfig/`，构建会自动带上。

当前 syscfg 的关键配置（详见 `user/docs/SysConfig配置说明.md`）：

| 外设 | 配置 |
| --- | --- |
| UART_0 / 1 / 3 / 4 / 7 | 115200、FIFO、RX + RX_TIMEOUT 中断、**TX DMA（DMA_CH0…CH4）**<br>**UART_7 = 打印串口**（PB17 TX / PB18 RX），统一用 `debug_printf()` |
| MCAN0 | 经典 CAN 1 Mbps、开启中断（RF0N + TC，不使能 TEFN） |
| PWM_A0 | TIMA0 四通道（PB8/PB12/PA10/PB13） |
| PWM_G12_BUZZER | TIMG12 CC1（PB14），由 device 层 `DeviceBuzzer` 使用 |
| QEI_G8 / QEI_G9 | TIMG8（PB15/PB16）/ TIMG9（PB7/PB9） |
| I2C_0_OLED / I2C_1 / I2C_2 | I2C0（PB0/PB1）/ I2C1（PA3/PA4）/ I2C2（PA29/PA30） |

---

## 6. 烧录

| 探针 | Linux | Windows |
| --- | --- | --- |
| **J-Link（推荐）** | `bash tool/JLink_flash.sh` | `tool\JLink_flash.bat` |
| CMSIS-DAP | `bash tool/OpenOCD_flash.sh` | `tool\OpenOCD_flash.bat` |

- 脚本自动定位 `build/<BUILD_TYPE>/<工程名>.elf`，也可传 `Release` / `RelWithDebInfo`。
- MSPM0 优先 J-Link：OpenOCD 对 MSPM0 偶发锁芯片，且**必须用带 `mspm0` 驱动的 OpenOCD**
  （Ubuntu 源里的 0.12.0 没有）。本工程用 `tool/openocd-server` 自动挑选，并自带 `tool/mspm0.cfg`。
- Windows 下 `JLINK_HOME` / `OPENOCD_HOME` 可覆盖默认安装路径。

## 7. 调试

`F5` 选择配置：

| 配置 | 说明 |
| --- | --- |
| `jlink-debug` | Cortex-Debug + J-Link，`device MSPM0G3519`，SVD 外设寄存器、live watch |
| `cmsis-dap-debug` | Cortex-Debug + OpenOCD（`tool/daplink.cfg`） |

两个配置都 `runToEntryPoint: main`，SVD 用 `tool/MSPM0G351X.svd`。

## 8. 常用命令

```bash
cmake --build --preset Debug --clean-first                        # 全量重编
bash tool/JLink_flash.sh                                         # 烧录
```

## 9. 已知限制（本版）

- 滚轮（SA/SB 4 倍频 + SS 按压）封装在 M0BSP 的 `device/encoder_wheel.hpp`
  （`DeviceEncoderWheel`，一格 = 4 个计数）；KEY 是独立的 `DeviceKey`，与 SS 不共用事件。
  菜单与自主业务按键任务未迁移。
- 业务任务（巡线 / 电机 / 里程计 / OLED 等）与协议层**未迁移**：`user/app` 默认只有系统任务，
  按 `user/app/task/` 的约定自行添加。
- M0BSP 的 `code/device/fort.h`（8×16 字模）来源待确认，暂随库保留。
- M0BSP 支持范围：MSPM0G3519 实板；MSPM0G3507 **仅编译验证**（`middlewares/M0BSP/compile_check/350x`）；其他 MSPM0 型号未验证、允许编译。

## 10. 文档

- `user/docs/实施记录与代码检查指南.md` —— 从 0 到 1 的完整实施记录 + 逐项代码检查路径
- `user/docs/迁移映射.md` —— `MSPM0_FreeRTOS_BDC_Core` → 本工程的逐项映射（旧路径 → 新路径）
- `user/docs/SysConfig配置说明.md` —— 本次对 `.syscfg` 做的改动与理由
- `tool/README.md` —— 烧录脚本细节
- `user/docs/开发者提醒-M0BSP重构与上板验证.md` —— **开发者先读**：中断契约、API 迁移、上板验证结果、总变更清单
- `middlewares/M0BSP/docs/irq.md` —— M0BSP 中断契约与 G350x/G351x 向量表（库侧文档入口）
- `middlewares/M0BSP/docs/编码规范.md`、`docs/code/` —— 库编码规范与分层索引
