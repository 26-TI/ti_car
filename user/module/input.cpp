/**
 * @file input.cpp
 * @brief 输入模块实现：编码器 4 倍频计数
 *
 * 引脚宏取自 SysConfig（KEY_PORT / KEY_PIN_ENCODER_S*），EXTI 对象在 board_cfg.hpp。
 * 编码器以中断驱动：A/B 任一相跳变进 GROUP1，board_irq.cpp 把中断转给
 * exti_encoder_a/b，再由注册的处理函数查表累加。
 */

#include "input.hpp"

#include "board_cfg.hpp"

#include "bsp/bsp_encoder_exti.hpp"

#include "service/system/fault_record.hpp"
#include "service/system/status_code.hpp"

namespace
{
  /* 编码器极性/方向：接线反了就改这三个 */
  constexpr bool kInvertA   = false; ///< A 相电平取反
  constexpr bool kInvertB   = false; ///< B 相电平取反
  constexpr bool kInvertDir = false; ///< 计数方向翻转

  BspEncoderExti s_encoder;
} // namespace

void input_init(void)
{
  /* 编码器：A/B 同端口、双边沿中断（引脚中断由 SysConfig 配置） */
  M0BSP_CHECK(s_encoder.init({.port       = KEY_PORT,
                              .pin_a      = KEY_PIN_ENCODER_SA_PIN,
                              .pin_b      = KEY_PIN_ENCODER_SB_PIN,
                              .invert_a   = kInvertA,
                              .invert_b   = kInvertB,
                              .invert_dir = kInvertDir})
              == Status::OK);

  /* 按键设备：SS / KEY 只用 EXTI 的边沿时刻，判定交给 DeviceKey 轮询 */
  M0BSP_CHECK(device_encoder_sw.init() == Status::OK);
  M0BSP_CHECK(device_key.init() == Status::OK);
}

void input_encoder_on_edge(void)
{
  s_encoder.on_edge();
}

int32_t input_encoder_count(void)
{
  return s_encoder.count();
}

int32_t input_encoder_take_delta(void)
{
  return s_encoder.take_delta();
}

void input_encoder_reset(void)
{
  s_encoder.reset(0);
}
