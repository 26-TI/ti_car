# 开发者提醒：M0BSP 重构与上板验证

> 日期：2026-12-05　适用：当前 `ti_car` 工作树（`user/` 未跟踪、`middlewares/M0BSP` dirty）。
> 本文是开发提醒 + 变更清单；中断契约的完整规则见
> `middlewares/M0BSP/docs/irq.md`，实测记录见 `middlewares/M0BSP/docs/实测记录.md`。

## 1. 先记住三条硬约束

1. **SysConfig 是硬件配置的唯一来源。** 时钟、引脚、复用、外设模式、波特率、滤波器、Message RAM、FIFO 阈值、RX 超时、QEI load、DMA 触发/宽度/模式、中断源使能，全部由 SysConfig 生成；库内不写这些配置寄存器。
2. **IRQ 全暴露。** 向量函数 `*_IRQHandler`、NVIC 使能/优先级/清 pending、`portYIELD_FROM_ISR`、共享 GROUP1 分发，全部在宿主 `user/board/board_irq.cpp`；库内 0 个 `*_IRQHandler`。
3. **不允许运行时多态、不允许过度复杂。** 不用 `virtual` / `std::function` / 运行期注册表；不引入 X-macro 实例清单、代码生成器、模板显式实例化白名单。

## 2. 新增/修改一个外设时，按这个顺序检查

- [ ] **SysConfig**：实例、引脚、时钟、模式、FIFO/超时/滤波器、DMA 触发、**中断源使能**全部配好。
- [ ] **驱动 `init()`**：只保存 Config、创建 RTOS 缓冲、做只读校验；不写配置寄存器、不碰 NVIC。
- [ ] **驱动 ISR 方法**：只读状态、清自己的挂起位、搬数据、填 `woken`；不 yield、不阻塞。
- [ ] **`board_irq.cpp`**：补向量函数（`extern "C"`，名字与 startup 一致）；在 `board_irq_enable()` 补优先级/清 pending/NVIC，并更新 `kEnabledIrqMask`。
- [ ] **检查**：`check_layers.py`、Debug/Release 构建、350x compile check。
- [ ] **上板**：读 `fault_record`、`NVIC->ISER[0]`、优先级；做一次故障注入（删 handler）确认自检。
- [ ] **文档**：`docs/irq.md`（契约/向量表）、`docs/实测记录.md`（结果）同步。

## 3. 本轮 API 变更（迁移必读）

| 旧接口 | 新接口 |
| --- | --- |
| `BspUart::Config::irq` | 删除；NVIC 由宿主 `board_irq_enable()` 负责 |
| `BspCan::Config::irq`、`enable_irq()` / `disable_irq()` | 删除；中断源由 SysConfig 配置，NVIC 由宿主管 |
| `BspUart::uart_printf()` | `console::printf(uart, fmt, ...)`（`service/console.hpp`） |
| `BspGpioExti::set_isr_handler()` / `clear_isr_handler()` | 删除；GROUP1 直接调用 `on_exti_isr()` + 具体设备函数 |
| `BspGpioExti::on_exti_isr(BaseType_t *)` | `on_exti_isr()`（无回调、无 `woken`） |
| `BspCan::isr_handler()` | `isr_handler(BaseType_t *woken)` |
| `BspQei::init()` 自动写 32767 | 库不再写；宿主按需 `set_count(32767)` |

> 长按行为保持原语义：`PRESS` 计数 +1；按住满 1 s 报一次 `LONG` 并响；长按后松开**不再**报 `SHORT`、不再响。

## 4. SysConfig 必须配置的内容（库只读校验，不代劳）

| 外设 | 必须配置 |
| --- | --- |
| UART | FIFO 使能、RX FIFO 阈值（当前 1/2）、RX 超时（当前 6）、`RX + RX_TIMEOUT + DMA_DONE_TX` 中断、TX DMA 通道与触发 |
| MCAN | 经典 CAN、位时序、Message RAM、滤波器、line0 的 `RF0N + TC`（可选 `RF0L`）；**不要使能 TEFN** |
| GPIO EXTI | 输入/上下拉/边沿、每脚 IMASK、GROUP1 |
| QEI | QEI 模式、load、启动 |
| PWM | 定时器、通道、周期 |
| I2C | 控制器使能、速率 |

库会对 UART（三个中断位 + DMA 触发）和 MCAN（`RF0N+TC`，且拒绝 TEFN）做只读校验；不匹配返回 `BAD_ARG`，由 `M0BSP_CHECK` 记录 `fault_record` 后停机。

## 5. 上板验证结果（MSPM0G3519，J-Link 4 MHz，UART7 115200）

### 启动自检

| 检查 | 实测 |
| --- | --- |
| `fault_record.magic` | 清零后运行 2 s 保持 0 |
| `NVIC->ISER[0]` | `0x0800E04A`（7 个向量，无多余位） |
| `MCAN_IE` / line0 `IMASK` | `0x201` / `0x1` |
| `UART7 CPU_INT.IMASK` | `0x10401` |
| `sys_state` 事件位 | `0x400000`（RUNNING） |
| `g_idle_pct` | 80–88% |
| NVIC 优先级 | GROUP1=0x80，UART/CAN=0x40 |

### 功能

- UART7 启动横幅、上电三音、按键音、LED 1 s、电子开关 3 s、OLED 三行：现场确认正常。
- 编码器：`_count 16→52`，A/B 边沿 `8→26/40`，方向正确。
- 按键：`g_switch_press_count 0→4`，SS 边沿 0→8；用户确认短/长按行为正确。
- **KEY EXTI 待确认**：`exti_key._edges` 仍为 0（GPIOA `IMASK` 含 PA31），功能由 DeviceKey 轮询/现场确认通过；建议单独查 PA31 接线或是否走中断。

### 故障注入（均已恢复基线并重烧）

| 实验 | 改动 | 实测 |
| --- | --- | --- |
| A 向量自检 | 注释 `UART7_IRQHandler`，保留 NVIC 使能 | `fault_record`：`board_irq.cpp:176`，kind 1，tick 0/ipsr 0/task 空 |
| B1 MCAN 只读校验 | SysConfig 加入 TEFN | `fault_record`：`board_cfg.cpp:99`；`MCAN_IE=0x1201` |
| B2 UART 只读校验 | 删除 UART7 `DMA_DONE_TX` | `fault_record`：`board_cfg.cpp:39`；`UART7 IMASK=0x401` |

### 构建与检查

- Debug text 55,328 / data 1,768 / bss 38,016；SRAM 39,784 B（60.71%）；FLASH 57,024 B（10.88%）。
- Release text 42,648 B。
- `check_layers.py`：OK。
- 350x 编译验证：FLASH 6,352 B / SRAM 2,056 B，通过。

## 6. 已知问题 / 未测项（不要当成已支持）

1. **KEY(PA31) EXTI**：边沿计数为 0；功能正常但建议确认硬件接线/是否只走轮询。
2. **CAN 收发未测**：只验证 `init()` 与 `MCAN_IE`；`isr_handler`、RF0L、TX 竞态修复未经过总线。
3. **UART7 RX 未测**：应用不消费 RX；只验证 TX 横幅与 IMASK。
4. **I2C1/2、PWM_A0、QEI 未测**：本轮无对应器件/驱动器。
5. **物理断电冷启动未单独记录**：本轮用 J-Link reset；历史 `746f50b` 有 SYSPLL 无超时等待的冷启动风险。
6. **OLED 历史问题仍在**：当前没有 200 ms 等待/失败重试，`IicOled::init()` 不检查 ACK；花屏时先按历史问题处理。
7. **OpenOCD 配置速度不一致**：`tool/daplink.cfg` 仍 50000、`tool/jlink.cfg` 仍 10000；本轮不用，但后续用 OpenOCD 前应统一。
8. **工作树未提交**：`user/` 未跟踪、M0BSP dirty；不能靠 `git checkout -- .` 回滚。

## 7. 总变更清单（本次会话）

### 7.1 M0BSP 库

**修改**

- `code/bsp/bsp_uart.hpp`：删 `Config::irq`、NVIC、FIFO/超时/中断源写入、`uart_printf`；init 只建 StreamBuffer + 只读校验；TX 临界区。
- `code/bsp/bsp_can.hpp`：删 `Config::irq`、`enable_irq()`/`disable_irq()`、`DL_MCAN_config`/滤波器写入；`isr_handler(BaseType_t*)`、只清 owned mask、处理 RF0L；**MCAN 中断校验改读 `MCAN_IE`（0x7054）并拒绝 TEFN**；TX 临界区。
- `code/bsp/bsp_gpio_exti.{hpp,cpp}`：删类型擦除回调；`on_exti_isr()` 无参数。
- `code/bsp/bsp_qei.{hpp,cpp}`：删 init 计数初值写入。
- `code/device/key.hpp`：修正默认构造 + init 示例。
- `code/service/system/fault_record.cpp`：改为包含 `bsp/bsp_mspm0.hpp`。
- 其余 BSP 头（gpio/i2c/pwm/encoder_exti）：统一包含 `bsp/bsp_mspm0.hpp`。
- `code/tasks/cpu_monitor_task.cpp`：注释示例改为 `console::printf`。
- `README.md`：支持矩阵、IRQ 契约、API 迁移表。

**新增**

- `code/bsp/bsp_mspm0.hpp`：唯一 include `ti_msp_dl_config.h` + 系列宏 `M0BSP_SERIES_350X/351X/UNVERIFIED`。
- `code/service/console.hpp`：`console::printf`。
- `code/tasks/freertos_hooks.cpp`：`CPU_RunTime` + tick/栈溢出/堆失败钩子（从宿主移入，库内强定义）。
- `tools/check_layers.py`。
- `docs/irq.md`、`docs/编码规范.md`、`docs/实测记录.md`、`docs/code/{README,bsp,device,service,tasks}.md`。
- `compile_check/350x/`（最小 3507 SysConfig、startup/linker、FreeRTOS、`compile_probe.cpp`、`build.sh`、README）。

### 7.2 宿主工程

**修改**

- `user/board/board_irq.cpp`：全部向量手写；`board_irq_enable()`（优先级、清 pending、NVIC、`NVIC_GetVector`/`Default_Handler` 自检、`ISER` 掩码检查）；GROUP1 直接调用 + `input_encoder_on_edge()`；`clear_unclaimed_port()` 加 `DL_GPIO_isPowerEnabled()` 门控。
- `user/board/board_cfg.cpp`：去掉 `.irq`、`enable_irq()`；QEI `set_count(32767)`；G351x 断言。
- `user/board/board_cfg.hpp`：`debug_printf` 改 `console::printf`；NVIC 注释修正。
- `user/module/input.{cpp,hpp}`：暴露 `input_encoder_on_edge()`；删回调注册与 NVIC。
- `user/app/main.cpp`：加入 `board_irq_enable()`。
- `sysconfig/MSPM0G3519_CAR.syscfg`：UART FIFO 1/2 + RX 超时 6；MCAN `RF0N+TC`（不使能 TEFN）。
- `sysconfig/ti_msp_dl_config.{c,h}`：重新生成。
- `tool/JLink_flash.sh`：`speed 50000` → `4000`。
- `README.md`：MCAN 说明、M0BSP 支持矩阵/文档入口。
- `user/docs/SysConfig配置说明.md`：顶部加“重构后已过期”注记。
- 删除 `user/board/freertos_hooks.cpp`：`CPU_RunTime` 与三个 FreeRTOS 钩子移入 M0BSP `code/tasks/freertos_hooks.cpp`。
- `.vscode/tasks.json`：新增 `SysConfig` / `SysConfig_Gen` 两个任务。
- `.vscode/settings.json`：更新 `[⚙️ SysConfig]` / `[🧩 生成配置]` 的 tooltip。

**新增**

- `user/board/board_irq.hpp`：`board_irq_enable()` 声明。
- `tool/SysConfig_open_and_generate.sh`：打开图形化 SysConfig，关闭后自动 CLI 生成；`--gen-only` 只生成。

### 7.3 不属于本次修改的工作区内容

`CMakeLists.txt`、`Docs/` 与 `User/` 的删除、`user/` 整体新增，以及 SysConfig 里 GPIO `RISE → RISE_FALL` 等，都是此前未提交的重构；`.vscode/tasks.json` 的其余内容也是此前改动，本次只新增了 `SysConfig` / `SysConfig_Gen` 两个任务。提交前请确认范围。

## 8. 常用命令

```bash
# 构建与检查
cmake --preset Debug && cmake --build --preset Debug
cmake --build --preset Release
python3 middlewares/M0BSP/tools/check_layers.py
bash middlewares/M0BSP/compile_check/350x/build.sh

# 烧录（J-Link 4 MHz；脚本已改 speed 4000）
bash tool/JLink_flash.sh Debug

# 图形化 SysConfig：VS Code Task Button [⚙️ SysConfig]，等价于
bash tool/SysConfig_open_and_generate.sh
# 只跑 CLI 重新生成（不打开 GUI）
bash tool/SysConfig_open_and_generate.sh --gen-only
```

- 串口：UART7（PB17 TX / PB18 RX）115200 8N1，只有一行启动横幅。
- 调试：VS Code `jlink-debug`（`build/Debug`，SVD `tool/MSPM0G351X.svd`）。
- Live watch 用符号名：`fault_record`、`sys_state`、`g_idle_pct`、`CPU_RunTime`、`g_switch_press_count`。

## 9. 禁止 / 易错点

- **不要在库里定义/声明 `*_IRQHandler`**；不要调用 `NVIC_*`、不要在库里 `portYIELD_FROM_ISR`。
- **不要在 `init()` 里私自初始化硬件**：MCAN 位时序/滤波器、UART FIFO/超时、QEI 初值、中断源使能都不行。
- **不要用 `DL_MCAN_getEnabledInterrupts()` 判断 MCAN 中断使能**：它读的是 MSP wrapper 的 `IMASK`（line 使能），不是 `MCAN_IE`。正确做法：读 `MCANSS.MCAN.MCAN_IE` 校验 `RF0N|TC` 并拒绝 TEFN，另查 line0 `IMASK`。
- **读 GPIOC 前先 `DL_GPIO_isPowerEnabled()`**：SysConfig 当前只给 GPIOA/B 上电。
- **J-Link 不要用 50000 kHz**：用 4000（失败再 1000）。
- **不要 `git checkout -- .` / `git submodule update --force`**：会破坏未跟踪的 `user/` 与 dirty 子模块；故障注入前做文件级备份。
- **不要把 `uart_printf` 加回 bsp**：它已移到 `service/console.hpp`。
- **不要在 `user/board` 重复定义 `CPU_RunTime` / `vApplication*Hook`**：库内 `code/tasks/freertos_hooks.cpp` 已强定义。
- **不要引入运行时多态/X-macro/生成器**：保持 header-only 模板与静态分发。

## 10. 备份与现场

- 故障注入前的文件级备份：`~/ti_car_verify_backup/`
  （`user_snapshot`、`SysConfig_baseline`、`board_irq.cpp.baseline` 等）。
- 最终固件：基线 Debug 已烧录，`fault_record.magic=0`；J-Link GDB Server 已停止，探针空闲。
- 未创建任何 commit；提交前建议先确认工作树范围并打 tag。
