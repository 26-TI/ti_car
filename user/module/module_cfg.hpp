/**
 * @file module_cfg.hpp
 * @brief 模块层入口：`module_init()` 统一初始化本层的各个模块
 *
 * 模块层介于 app 与 device 之间：把若干 device / bsp 对象组合成应用可直接使用的功能
 * （输入、底盘、页面…），不含业务策略。当前只有输入模块。
 */

#ifndef __MODULE_CFG_HPP__
#define __MODULE_CFG_HPP__

#include "input.hpp"

/**
 * @brief 模块层统一初始化
 *
 * @note 在 `board_init()` 之后、调度器启动前调用；
 *       内部失败一律由 `M0BSP_CHECK` 记录现场并停机，因此不需要返回值。
 */
void module_init(void);

#endif /* __MODULE_CFG_HPP__ */
