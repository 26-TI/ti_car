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
constexpr UBaseType_t kCpuMonStack    = 0x100U; ///< CPU 监控任务栈（StackType_t）
constexpr UBaseType_t kCpuMonPrio     = 1U;     ///< 仅高于空闲任务
constexpr UBaseType_t kHeartbeatStack = 0x100U; ///< 心跳任务栈
constexpr UBaseType_t kHeartbeatPrio  = 2U;     ///< 心跳任务优先级
constexpr UBaseType_t kInputStack     = 0x100U; ///< 输入任务栈
constexpr UBaseType_t kInputPrio      = 2U;     ///< 输入任务优先级
constexpr UBaseType_t kOledStack      = 0x180U; ///< OLED 任务栈
constexpr UBaseType_t kOledPrio       = 1U;     ///< OLED 任务优先级
} // namespace

void app_init(void)
{
  /* 用户模块初始化（库内 bsp / device 已在 board_init() 完成） */
  module_init();

  /* 上电变调提示音（阻塞约 360 ms，此时还没起调度器） */
  boot_tune_play();

  M0BSP_CHECK(xTaskCreate(cpu_monitor_task, "cpu_mon", kCpuMonStack, nullptr, kCpuMonPrio, nullptr) == pdPASS);

  M0BSP_CHECK(xTaskCreate(heartbeat_task, "heart", kHeartbeatStack, nullptr, kHeartbeatPrio, nullptr) == pdPASS);

  M0BSP_CHECK(xTaskCreate(input_task, "input", kInputStack, nullptr, kInputPrio, nullptr) == pdPASS);

  M0BSP_CHECK(xTaskCreate(oled_task, "oled", kOledStack, nullptr, kOledPrio, nullptr) == pdPASS);

  /* 业务任务请在 user/app/task/ 下实现，并在这里创建 */
}
