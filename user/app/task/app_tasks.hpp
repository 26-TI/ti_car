/**
 * @file app_tasks.hpp
 * @brief 应用层任务入口（心跳 / 输入事件 / OLED / 上电音）
 */

#ifndef __APP_TASKS_HPP__
#define __APP_TASKS_HPP__

#include <stdint.h>

/* ==================== 任务开关（应用层配置） ==================== */

#define APP_ENABLE_HEARTBEAT 1 ///< LED + 两路电子开关心跳
#define APP_ENABLE_INPUT 1     ///< EXTI 输入（编码器/按键）与提示音
#define APP_ENABLE_OLED 1      ///< OLED 显示

/* ==================== 任务参数 ==================== */

#define APP_HEARTBEAT_STACK 0x100U
#define APP_HEARTBEAT_PRIO 2U
#define APP_INPUT_STACK 0x100U
#define APP_INPUT_PRIO 2U
#define APP_OLED_STACK 0x180U
#define APP_OLED_PRIO 1U

#ifdef __cplusplus
extern "C"
{
#endif

  /** @brief 心跳任务：LED 每 1 s 翻转 + 5V/VCC 电子开关 3 s 高 / 3 s 低 */
  void heartbeat_task(void *arg);

  /** @brief 按键任务：SS/KEY 去抖后按下计数，短按 / 长按响蜂鸣器 */
  void input_task(void *arg);

  /** @brief OLED 任务：显示 helloworld 与 SA/SB、SS/KEY 计数 */
  void oled_task(void *arg);

  /** @brief 上电变调提示音（阻塞，调度器启动前调用） */
  void boot_tune_play(void);

  /** @brief SS + KEY 按下次数（任务里累加） */
  extern volatile uint32_t g_switch_press_count;

#ifdef __cplusplus
}
#endif

#endif /* __APP_TASKS_HPP__ */
