/**
 * @file input_task.cpp
 * @brief 按键任务：轮询滚轮（SA/SB + SS）与独立 KEY，按下计数，短按 / 长按提示音
 *
 * 分工：
 *   - 滚轮 SA/SB 的 4 倍频→拨格、SS 去抖：M0BSP 的 DeviceEncoderWheel（device_wheel）
 *   - KEY 是独立按键：M0BSP 的 DeviceKey（device_key）
 *   - EXTI 只提供边沿时刻（SA/SB/SS/KEY 均为双边沿），按下判定靠 10 ms 采样
 */

#include "task/app_tasks.hpp"

#include "FreeRTOS.h" // IWYU pragma: keep
#include "task.h"

#include "board_cfg.hpp"

#include "service/system/system.hpp"

extern "C"
{
  /** @brief 滚轮 SS 按下次数（任务里累加，OLED 显示用） */
  volatile uint32_t g_ss_press_count = 0U;
  /** @brief 独立按键 KEY 按下次数（任务里累加，OLED 显示用） */
  volatile uint32_t g_key_press_count = 0U;
}

namespace
{
/* ---- 本任务的业务配置 ---- */
constexpr uint32_t kBeepFreqHz = 2700U; ///< 按下提示音频率
constexpr uint32_t kBeepMs     = 60U;   ///< 提示音时长
constexpr uint32_t kPollMs     = 10U;   ///< 按键采样周期（即去抖 / 长按的判定分辨率）

uint32_t s_beep_until = 0U; ///< 提示音结束 tick，0 = 没在响
} // namespace

/* ==================== 任务 ==================== */

void input_task(void *arg)
{
  (void)arg;

  sys_state.wait_running();

  for (;;)
  {
    const uint32_t now = static_cast<uint32_t>(xTaskGetTickCount());

    /* SS 和 KEY 是两个独立设备：各自取事件、各自计数，不合并 */
    const DeviceEncoderWheel::Sample wheel   = device_wheel.update();
    const DeviceKey::Event           evt_key = device_key.update();

    if (wheel.button == DeviceKey::Event::PRESS)
    {
      g_ss_press_count = g_ss_press_count + 1U;
    }

    if (evt_key == DeviceKey::Event::PRESS)
    {
      g_key_press_count = g_key_press_count + 1U;
    }

    /* 短按松开、长按达标各响一声；关声交给本循环，不阻塞采样 */
    const bool ss_beep  = (wheel.button == DeviceKey::Event::SHORT) || (wheel.button == DeviceKey::Event::LONG);
    const bool key_beep = (evt_key == DeviceKey::Event::SHORT) || (evt_key == DeviceKey::Event::LONG);

    if (ss_beep || key_beep)
    {
      device_buzzer.set_frequency(kBeepFreqHz);
      device_buzzer.on();
      s_beep_until = now + kBeepMs;
    }

    if ((s_beep_until != 0U) && (now >= s_beep_until))
    {
      device_buzzer.off();
      s_beep_until = 0U;
    }

    vTaskDelay(pdMS_TO_TICKS(kPollMs));
  }
}
