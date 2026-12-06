/**
 * @file app_tasks.hpp
 * @brief 应用层任务入口（心跳 / 输入事件 / OLED / 上电音）
 *
 * @note 任务开关、栈深、优先级都在 app_task.cpp 的匿名 namespace 里用
 *       `constexpr` 定义，需要调整时直接改那里的值，不再使用宏。
 */

#ifndef __APP_TASKS_HPP__
#define __APP_TASKS_HPP__

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

  /** @brief 心跳任务：LED 每 1 s 翻转 + 5V/VCC 电子开关 3 s 高 / 3 s 低 */
  void heartbeat_task(void *arg);

  /** @brief 按键任务：滚轮 SS 与独立 KEY 各自去抖、按下计数，短按 / 长按响蜂鸣器 */
  void input_task(void *arg);

  /** @brief OLED 任务：显示滚轮拨格 / 原始计数与 SS、KEY 计数 */
  void oled_task(void *arg);

  /** @brief 上电变调提示音（阻塞，调度器启动前调用） */
  void boot_tune_play(void);

  /** @brief 滚轮 SS 按下次数（任务里累加） */
  extern volatile uint32_t g_ss_press_count;

  /** @brief 独立按键 KEY 按下次数（任务里累加） */
  extern volatile uint32_t g_key_press_count;

#ifdef __cplusplus
}
#endif

#endif /* __APP_TASKS_HPP__ */
