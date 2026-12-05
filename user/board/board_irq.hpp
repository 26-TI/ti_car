/**
 * @file board_irq.hpp
 * @brief 板级中断使能入口
 *
 * @note 所有外设中断源由 SysConfig 配置；向量函数在本目录的 board_irq.cpp 手写。
 *       本函数只负责 NVIC：优先级、清 pending、使能，以及“已使能向量必须有强 handler”
 *       的运行期自检。必须在全部驱动 init() 成功后、调度器启动前调用。
 */

#ifndef __BOARD_IRQ_HPP__
#define __BOARD_IRQ_HPP__

/**
 * @brief 设置优先级并使能本板用到的 NVIC 中断，并校验向量表
 *
 * @note 失败由 M0BSP_CHECK 记录 fault_record 后停机。
 * @note 新增中断源时，同步修改 board_irq.cpp 的向量函数与本函数。
 */
void board_irq_enable(void);

#endif /* __BOARD_IRQ_HPP__ */
