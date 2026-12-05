/**
 * @file input.hpp
 * @brief 输入模块：编码器 SA/SB（4 倍频）的绑定与计数查询
 *
 * 分工：
 *   - 引脚：`board_cfg.hpp` 里的 `BspGpioExti` 对象，端口 / 引脚在 `board_init()` 绑定
 *   - 按键去抖参数：`board_cfg.hpp` 里的 `DeviceKey` 对象
 *   - 本模块：把 A/B 相线接到编码器、提供边沿处理入口与计数接口
 *   - 按键（SS / KEY）：由 `app/task/input_task.cpp` 周期轮询 `DeviceKey::update()`
 */

#ifndef __INPUT_HPP__
#define __INPUT_HPP__

#include <stdint.h>

/**
 * @brief 初始化输入模块：编码器绑相、按键设备初始化
 *
 * @note 在调度器启动前、`board_init()` 之后调用；失败由 `M0BSP_CHECK` 记录并停机。
 *       NVIC 由 `board_irq_enable()` 统一使能。
 */
void input_init(void);

/**
 * @brief 编码器边沿处理（只在 GROUP1_IRQHandler 里调用）
 *
 * @note 读取 A/B 当前电平并查表累加；状态未变时增量为 0，可无条件调用。
 */
void input_encoder_on_edge(void);

/** @brief 编码器 4 倍频累计位置（有符号，正转增 / 反转减） */
int32_t input_encoder_count(void);

/** @brief 取编码器增量（读后清零，任务里用） */
int32_t input_encoder_take_delta(void);

/** @brief 编码器计数清零 */
void input_encoder_reset(void);

#endif /* __INPUT_HPP__ */
