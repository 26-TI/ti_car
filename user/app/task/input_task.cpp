/**
 * @file input_task.cpp
 * @brief 按键任务：轮询 SS / KEY 的去抖状态机，按下计数，短按 / 长按提示音
 *
 * 分工：
 *   - 编码器 SA/SB 的 4 倍频计数在 module 层（input.cpp）
 *   - 引脚与去抖参数在 board_cfg.hpp（BspGpioExti / DeviceKey 对象）
 *   - EXTI 只提供边沿时刻（SA/SB/SS/KEY 均为双边沿），按下判定靠 10 ms 采样
 */

#include "task/app_tasks.hpp"

#include "FreeRTOS.h" // IWYU pragma: keep
#include "task.h"

#include "board_cfg.hpp"

#include "service/system/system.hpp"

extern "C"
{
  /** @brief SS + KEY 按下次数（任务里累加，OLED 显示用） */
  volatile uint32_t g_switch_press_count = 0U;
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
    const uint32_t          now     = static_cast<uint32_t>(xTaskGetTickCount());
    const DeviceKey::Event evt_sw  = device_encoder_sw.update();
    const DeviceKey::Event evt_key = device_key.update();

    if ((evt_sw == DeviceKey::Event::PRESS) || (evt_key == DeviceKey::Event::PRESS))
    {
      g_switch_press_count = g_switch_press_count + 1U;
    }

    /* 短按松开、长按达标各响一声；关声交给本循环，不阻塞采样 */
    if ((evt_sw == DeviceKey::Event::SHORT) || (evt_sw == DeviceKey::Event::LONG) ||
        (evt_key == DeviceKey::Event::SHORT) || (evt_key == DeviceKey::Event::LONG))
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
