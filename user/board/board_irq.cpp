/**
 * @file board_irq.cpp
 * @brief 全部外设中断入口 + NVIC 使能
 *
 * 契约：
 *   - 库内不定义任何 *_IRQHandler；所有向量函数都在本文件手写。
 *   - 外设级中断源由 SysConfig 配置，库 ISR 只消费。
 *   - NVIC 使能/优先级/清 pending 全部在 board_irq_enable() 里完成；
 *     每个向量末尾恰好一次 portYIELD_FROM_ISR(woken)。
 *   - 漏写 handler 时启动文件的 weak Default_Handler 会死循环；
 *     board_irq_enable() 用 NVIC_GetVector 与 Default_Handler 比较做运行期自检。
 *
 * @note UART0 → bsp_uart0、UART1 → bsp_uart1、UART3 → bsp_uart3、
 *       UART4 → bsp_uart4、UART7 → bsp_uart7，CANFD0 → bsp_can。
 *       改绑外设时，这里“对象 ↔ 向量”的对应关系要跟着改。
 */

#include "board_irq.hpp"

#include "FreeRTOS.h" // IWYU pragma: keep
#include "task.h"

#include "board_cfg.hpp"
#include "input.hpp"

#include "service/system/fault_record.hpp"

/* ==================== 共享 GROUP1 的兜底清位 ==================== */

/** @brief 启动文件里的默认 handler 目标；用于判断某向量是否仍未接管 */
extern "C" void Default_Handler(void);

namespace
{
/** @brief 清除某 GPIO 端口上“已使能但无人认领”的挂起位，防中断风暴 */
void clear_unclaimed_port(GPIO_Regs *port)
{
  /* PWREN 关闭时寄存器不可访问（GPIOC 当前未在 SysConfig 里上电） */
  if (!DL_GPIO_isPowerEnabled(port))
  {
    return;
  }

  const uint32_t pending = DL_GPIO_getEnabledInterruptStatus(port, 0xFFFFFFFFU);
  if (pending != 0U)
  {
    DL_GPIO_clearInterruptStatus(port, pending);
  }
}

void clear_unclaimed_gpio_irq(void)
{
  clear_unclaimed_port(GPIOA);
  clear_unclaimed_port(GPIOB);
#if M0BSP_SERIES_351X
  clear_unclaimed_port(GPIOC);
#endif
}

bool vector_is_default(IRQn_Type irq)
{
  const uint32_t vec = NVIC_GetVector(irq);
  return (vec & ~1U) == (reinterpret_cast<uint32_t>(&Default_Handler) & ~1U);
}

/** @brief 本板使能的中断掩码（ISER[0]）；新增中断时同步修改 */
constexpr uint32_t kEnabledIrqMask = (1UL << UART_0_INST_INT_IRQN) | (1UL << UART_1_INST_INT_IRQN) | (1UL << UART_3_INST_INT_IRQN) | (1UL << UART_4_INST_INT_IRQN) | (1UL << UART_7_INST_INT_IRQN) | (1UL << MCAN0_INST_INT_IRQN) | (1UL << KEY_INT_IRQN);
} // namespace

/* ==================== UART ==================== */

extern "C" void UART0_IRQHandler(void)
{
  BaseType_t woken = pdFALSE;
  bsp_uart0.handle_isr(&woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void UART1_IRQHandler(void)
{
  BaseType_t woken = pdFALSE;
  bsp_uart1.handle_isr(&woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void UART3_IRQHandler(void)
{
  BaseType_t woken = pdFALSE;
  bsp_uart3.handle_isr(&woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void UART4_IRQHandler(void)
{
  BaseType_t woken = pdFALSE;
  bsp_uart4.handle_isr(&woken);
  portYIELD_FROM_ISR(woken);
}

extern "C" void UART7_IRQHandler(void)
{
  BaseType_t woken = pdFALSE;
  bsp_uart7.handle_isr(&woken);
  portYIELD_FROM_ISR(woken);
}

/* ==================== CAN ==================== */

extern "C" void CANFD0_IRQHandler(void)
{
  BaseType_t woken = pdFALSE;
  bsp_can.isr_handler(&woken);
  portYIELD_FROM_ISR(woken);
}

/* ==================== GPIO（GROUP1：GPIOA/B/C + COMP + TRNG） ==================== */

extern "C" void GROUP1_IRQHandler(void)
{
  /* 每个 EXTI 对象只清自己的引脚；编码器状态机由 input_encoder_on_edge() 更新。
   * 编码器在 (A,B) 状态未变时增量为 0，可无条件调用。 */
  exti_encoder_a.on_exti_isr();
  exti_encoder_b.on_exti_isr();
  exti_encoder_sw.on_exti_isr();
  exti_key.on_exti_isr();
  input_encoder_on_edge();

  /* SysConfig 使能了但本板未接的引脚：清掉挂起位，避免反复进中断 */
  clear_unclaimed_gpio_irq();

  portYIELD_FROM_ISR(pdFALSE);
}

/* ==================== NVIC ==================== */

void board_irq_enable(void)
{
  /* 优先级：UART/CAN = 1，GROUP1 = 2；SysTick/PendSV 由 CM0 port 设最低 */
  NVIC_SetPriority(UART_0_INST_INT_IRQN, 1);
  NVIC_SetPriority(UART_1_INST_INT_IRQN, 1);
  NVIC_SetPriority(UART_3_INST_INT_IRQN, 1);
  NVIC_SetPriority(UART_4_INST_INT_IRQN, 1);
  NVIC_SetPriority(UART_7_INST_INT_IRQN, 1);
  NVIC_SetPriority(MCAN0_INST_INT_IRQN, 1);
  NVIC_SetPriority(KEY_INT_IRQN, 2);

  NVIC_ClearPendingIRQ(UART_0_INST_INT_IRQN);
  NVIC_ClearPendingIRQ(UART_1_INST_INT_IRQN);
  NVIC_ClearPendingIRQ(UART_3_INST_INT_IRQN);
  NVIC_ClearPendingIRQ(UART_4_INST_INT_IRQN);
  NVIC_ClearPendingIRQ(UART_7_INST_INT_IRQN);
  NVIC_ClearPendingIRQ(MCAN0_INST_INT_IRQN);
  NVIC_ClearPendingIRQ(KEY_INT_IRQN);

  NVIC_EnableIRQ(UART_0_INST_INT_IRQN);
  NVIC_EnableIRQ(UART_1_INST_INT_IRQN);
  NVIC_EnableIRQ(UART_3_INST_INT_IRQN);
  NVIC_EnableIRQ(UART_4_INST_INT_IRQN);
  NVIC_EnableIRQ(UART_7_INST_INT_IRQN);
  NVIC_EnableIRQ(MCAN0_INST_INT_IRQN);
  NVIC_EnableIRQ(KEY_INT_IRQN);

  /* 运行期自检：每个已使能向量都必须是强 handler，不能落到 Default_Handler */
  M0BSP_CHECK(!vector_is_default(UART_0_INST_INT_IRQN));
  M0BSP_CHECK(!vector_is_default(UART_1_INST_INT_IRQN));
  M0BSP_CHECK(!vector_is_default(UART_3_INST_INT_IRQN));
  M0BSP_CHECK(!vector_is_default(UART_4_INST_INT_IRQN));
  M0BSP_CHECK(!vector_is_default(UART_7_INST_INT_IRQN));
  M0BSP_CHECK(!vector_is_default(MCAN0_INST_INT_IRQN));
  M0BSP_CHECK(!vector_is_default(KEY_INT_IRQN));

  /* 没有清单外的 NVIC 使能位 */
  M0BSP_CHECK(NVIC->ISER[0] == kEnabledIrqMask);
}
