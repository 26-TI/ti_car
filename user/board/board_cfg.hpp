/**
 * @file board_cfg.hpp
 * @brief 板级绑定：M0BSP 驱动对象与 SysConfig 实例的连接点
 *
 * @note 本文件 + board_cfg.cpp + board_irq.cpp 是**唯一**出现 SysConfig 实例名的地方。
 *       M0BSP 库内不出现任何板级宏；在 SysConfig GUI 里改名时只改这三处
 *       （对象绑定在 board_cfg.cpp，中断入口在 board_irq.cpp）。
 *
 * @note 只声明板上真实存在、且 SysConfig 里已配置的外设。
 *       输入的“引脚”是 bsp 层（BspGpioExti），“按键语义”是 device 层（DeviceKey）：
 *       这里把两者接起来，并把去抖 / 长按参数一次给全。
 */

#ifndef __BOARD_CFG_HPP__
#define __BOARD_CFG_HPP__

#include "ti_msp_dl_config.h" // IWYU pragma: keep

#include "bsp/bsp_can.hpp"
#include "bsp/bsp_encoder_exti.hpp"
#include "bsp/bsp_gpio.hpp"
#include "bsp/bsp_gpio_exti.hpp"
#include "bsp/bsp_i2c.hpp"
#include "bsp/bsp_pwm.hpp"
#include "bsp/bsp_qei.hpp"
#include "bsp/bsp_uart.hpp"

#include "device/buzzer.hpp"
#include "device/encoder_wheel.hpp"
#include "device/iic_oled.hpp"
#include "device/key.hpp"

#include "service/console.hpp"

/* ==================== UART（5 路，全部 TX DMA） ==================== */
/* 模板实参即缓冲配置：<RX_SIZE, TX_SIZE>，按实例各自独立 */

inline BspUart<64, 64>  bsp_uart0; ///< UART_0：PA0/PA1
inline BspUart<64, 64>  bsp_uart1; ///< UART_1：PB4/PB5
inline BspUart<64, 64>  bsp_uart3; ///< UART_3：PB2/PB3
inline BspUart<64, 64>  bsp_uart4; ///< UART_4：PB10/PB11
inline BspUart<64, 256> bsp_uart7; ///< UART_7：PB17(TX)/PB18(RX)，打印口

/* ==================== PWM ==================== */

inline BspPwm bsp_pwm_a0;     ///< PWM_A0（TIMA0，4 通道）
inline BspPwm bsp_pwm_buzzer; ///< PWM_G12_BUZZER（TIMG12，CC1 → PB14）

/* ==================== 蜂鸣器（device 层） ==================== */

inline DeviceBuzzer device_buzzer;

/* ==================== 编码器 ==================== */

inline BspQei bsp_qei_g8; ///< QEI_G8（TIMG8，PB15/PB16）
inline BspQei bsp_qei_g9; ///< QEI_G9（TIMG9，PB7/PB9）

/* ==================== I2C ==================== */

inline BspI2c bsp_i2c_oled; ///< I2C_0_OLED（实际控制器 I2C0，PB0/PB1）
inline BspI2c bsp_i2c_1;    ///< I2C_1（I2C1，PA3/PA4）
inline BspI2c bsp_i2c_2;    ///< I2C_2（I2C2，PA29/PA30）

/* ==================== CAN ==================== */

inline BspCan<32, 16> bsp_can; ///< MCAN0：RX 32 帧 / TX 16 帧

/* ==================== GPIO 输出 ==================== */

inline BspGpio bsp_led;    ///< LED（PB19，高电平点亮）
inline BspGpio bsp_sw_5v;  ///< 5V 电子开关（PA11，高电平导通）
inline BspGpio bsp_sw_vcc; ///< VCC 电子开关（PB6，高电平导通）

/* ==================== 滚轮（SA/SB + SS）与 KEY ==================== */
/* 对象默认构造；端口 / 引脚在 board_cfg.cpp 的 board_init() 里绑定 */

inline BspEncoderExti bsp_encoder_wheel; ///< SA（向上）/ SB（向下），4 倍频
inline BspGpioExti    exti_encoder_sw;   ///< SS（滚轮按下）
inline BspGpioExti    exti_key;          ///< KEY（独立按键）

/* 按键（device 层：去抖 + 短按/长按） */
inline DeviceKey device_encoder_sw(exti_encoder_sw,
                                   {.active_low = true, .debounce_ms = 15U, .long_press_ms = 1000U});

inline DeviceKey device_key(exti_key,
                            {.active_low = true, .debounce_ms = 15U, .long_press_ms = 1000U});

/* 滚轮设备：SA/SB 4 倍频 → 拨格，SS 按压 → DeviceKey 事件 */
inline DeviceEncoderWheel device_wheel(bsp_encoder_wheel,
                                       device_encoder_sw,
                                       {.counts_per_detent = 4U});

/* ==================== OLED（I2C0） ==================== */

inline IicOled device_oled; ///< SSD1306，地址 0x3C

/* ==================== 调试打印 ==================== */

/** @brief 1=debug_printf 走 bsp_uart7（UART_7）；0=编译为空 */
#ifndef M0BSP_DEBUG_PRINTF
#  define M0BSP_DEBUG_PRINTF 1
#endif

#if M0BSP_DEBUG_PRINTF
#  define debug_printf(...) console::printf(bsp_uart7, __VA_ARGS__)
#else
#  define debug_printf(...) ((void)0)
#endif

/**
 * @brief 绑定全部驱动对象到 SysConfig 实例
 *
 * @note 必须在 SYSCFG_DL_init() 之后、vTaskStartScheduler() 之前调用：
 *       内部会创建 FreeRTOS StreamBuffer；NVIC 由 board_irq_enable() 负责。
 *       任何一步 init 失败都由 M0BSP_CHECK 记录现场并停机。
 */
void board_init();

#endif /* __BOARD_CFG_HPP__ */
