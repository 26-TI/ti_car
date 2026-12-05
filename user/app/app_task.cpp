/**
 * @file app_task.cpp
 * @brief 应用层初始化与任务创建（模块层 → 系统任务 → 业务任务）
 */

#include "app_task.hpp"

#include "FreeRTOS.h" // IWYU pragma: keep
#include "task.h"

#include "module_cfg.hpp"
#include "task/app_tasks.hpp"
#include "tasks/task.hpp"

#include "service/system/fault_record.hpp"

namespace
{
  constexpr UBaseType_t kCpuMonStack = 0x100U; ///< CPU 监控任务栈（StackType_t）
  constexpr UBaseType_t kCpuMonPrio  = 1U;     ///< 仅高于空闲任务
} // namespace

void app_init(void)
{
#if APP_ENABLE_INPUT
  /* 上电变调提示音（阻塞约 360 ms，此时还没起调度器） */
  boot_tune_play();
  /* 输入模块：EXTI 注册 + 按键设备就绪 + NVIC（放在响铃之后，避免播放期间进中断） */
  module_init();
#endif

  M0BSP_CHECK(xTaskCreate(cpu_monitor_task, "cpu_mon", kCpuMonStack, nullptr, kCpuMonPrio, nullptr) == pdPASS);

#if APP_ENABLE_HEARTBEAT
  M0BSP_CHECK(xTaskCreate(heartbeat_task, "heart", APP_HEARTBEAT_STACK, nullptr, APP_HEARTBEAT_PRIO, nullptr) == pdPASS);
#endif

#if APP_ENABLE_INPUT
  M0BSP_CHECK(xTaskCreate(input_task, "input", APP_INPUT_STACK, nullptr, APP_INPUT_PRIO, nullptr) == pdPASS);
#endif

#if APP_ENABLE_OLED
  M0BSP_CHECK(xTaskCreate(oled_task, "oled", APP_OLED_STACK, nullptr, APP_OLED_PRIO, nullptr) == pdPASS);
#endif

  /* 业务任务请在 user/app/task/ 下实现，并在这里创建 */
}
