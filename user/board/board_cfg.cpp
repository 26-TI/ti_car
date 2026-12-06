/**
 * @file board_cfg.cpp
 * @brief 板级绑定：把 M0BSP 驱动对象绑到 SysConfig 生成的外设实例
 *
 * 约定：
 *   - 参数一律取自 SysConfig 生成的宏（UART_0_INST / DMA_CH0_CHAN_ID …），不写裸数字
 *   - init() 只做软件校验与引用保存，不碰硬件寄存器（硬件由 SYSCFG_DL_init() 配好）
 *   - 只绑定 SysConfig 里真实存在的外设；板子没有的东西不初始化
 */

#include "board_cfg.hpp"

#include "service/system/fault_record.hpp"

/* 本板级配置按 G3519（G351x）编写；换族需要另建 board 目录 */
static_assert(M0BSP_SERIES_351X, "ti_car 的 board_cfg.cpp 只适用于 G351x");

namespace
{
/* 滚轮接线极性：实物方向不对时只改这三个开关 */
constexpr bool kInvertWheelA   = false; ///< A 相电平取反
constexpr bool kInvertWheelB   = false; ///< B 相电平取反
constexpr bool kInvertWheelDir = false; ///< 计数方向翻转（SA 向上 / SB 向下）

/* ---- OLED（SSD1306） ---- */
constexpr uint8_t kOledAddr = 0x3CU; ///< I2C 从机地址

/**
 * @brief 屏幕方向（面板级：段重映射 + COM 扫描）
 *
 * 实机几何自检结果（FPC 在左、折到背面焊接的安装方向）：
 *   横粗线在上、竖粗线在右 → 仅左右镜像 → 需 A0 + C8（MIRROR_Y）。
 *   推导：本面板 A0+C0 实际是上下镜像，因此 A0+C8 才是"不镜像"。
 */
constexpr IicOled::Rotation kOledRotation = IicOled::Rotation::MIRROR_Y;

/**
 * @brief 字模镜像（只影响单个字形，不影响字符位置）
 *
 * 面板方向调好后字形即为正，默认 NONE；仅当单字还反时再改成 H / V / HV。
 */
constexpr IicOled::FontFlip kOledFontFlip = IicOled::FontFlip::NONE;
} // namespace

/* ==================== 绑定 ==================== */

void board_init()
{
  /* ---- UART：115200 8N1，RX 中断 + TX DMA ---- */
  M0BSP_CHECK(bsp_uart0.init({.uart = UART_0_INST, .dma_tx_chan = DMA_CH0_CHAN_ID, .dma_tx_trigger = UART_0_INST_DMA_TRIGGER}) == Status::OK);
  M0BSP_CHECK(bsp_uart1.init({.uart = UART_1_INST, .dma_tx_chan = DMA_CH1_CHAN_ID, .dma_tx_trigger = UART_1_INST_DMA_TRIGGER}) == Status::OK);
  M0BSP_CHECK(bsp_uart3.init({.uart = UART_3_INST, .dma_tx_chan = DMA_CH2_CHAN_ID, .dma_tx_trigger = UART_3_INST_DMA_TRIGGER}) == Status::OK);
  M0BSP_CHECK(bsp_uart4.init({.uart = UART_4_INST, .dma_tx_chan = DMA_CH3_CHAN_ID, .dma_tx_trigger = UART_4_INST_DMA_TRIGGER}) == Status::OK);
  M0BSP_CHECK(bsp_uart7.init({.uart = UART_7_INST, .dma_tx_chan = DMA_CH4_CHAN_ID, .dma_tx_trigger = UART_7_INST_DMA_TRIGGER}) == Status::OK);


  /* ---- PWM：TIMA0 四通道，装载值 5000 → 80 MHz / 5000 = 16 kHz ---- */
  M0BSP_CHECK(bsp_pwm_a0.init({.timer = PWM_A0_INST, .clk_freq = PWM_A0_INST_CLK_FREQ, .period = 5000U, .num_ch = 4U, .ch_idx = {GPIO_PWM_A0_C0_IDX, GPIO_PWM_A0_C1_IDX, GPIO_PWM_A0_C2_IDX, GPIO_PWM_A0_C3_IDX}}) == Status::OK);


  /* ---- PWM：TIMG12 → 蜂鸣器，周期按时钟 / 2700 Hz 算 ---- */
  M0BSP_CHECK(bsp_pwm_buzzer.init({.timer = PWM_G12_BUZZER_INST, .clk_freq = PWM_G12_BUZZER_INST_CLK_FREQ, .period = PWM_G12_BUZZER_INST_CLK_FREQ / 2700U, .num_ch = 1U, .ch_idx = {GPIO_PWM_G12_BUZZER_C1_IDX}}) == Status::OK);

  M0BSP_CHECK(device_buzzer.init({.pwm = &bsp_pwm_buzzer, .ch = 0U, .period = PWM_G12_BUZZER_INST_CLK_FREQ / 2700U, .clk_freq = PWM_G12_BUZZER_INST_CLK_FREQ}) == Status::OK);


  /* ---- 编码器（QEI 外设，仅绑定；滚轮的 EXTI 4 倍频由 DeviceEncoderWheel 处理） ---- */
  M0BSP_CHECK(bsp_qei_g8.init({.timer = QEI_G8_INST}) == Status::OK);
  M0BSP_CHECK(bsp_qei_g9.init({.timer = QEI_G9_INST}) == Status::OK);
  /* 库 init() 不写计数初值；这里按旧行为复位到 16 位中点（运行时 API） */
  bsp_qei_g8.set_count(32767U);
  bsp_qei_g9.set_count(32767U);


  /* ---- I2C ---- */
  M0BSP_CHECK(bsp_i2c_oled.init({.i2c = I2C_0_OLED_INST}) == Status::OK);
  M0BSP_CHECK(bsp_i2c_1.init({.i2c = I2C_1_INST}) == Status::OK);
  M0BSP_CHECK(bsp_i2c_2.init({.i2c = I2C_2_INST}) == Status::OK);


  /* ---- OLED：I2C0，地址 / 面板方向见本文件顶部常量 ---- */
  M0BSP_CHECK(device_oled.init(&bsp_i2c_oled, kOledAddr, kOledRotation) == Status::OK);
  device_oled.set_font_flip(kOledFontFlip);


  /* ---- GPIO 输出：LED 与两路电子开关（初始全低） ---- */
  M0BSP_CHECK(bsp_led.init({.port = LED_PORT, .pin = LED_PIN_LED_PIN}) == Status::OK);
  M0BSP_CHECK(bsp_sw_5v.init({.port = BREAKER_PIN_5V_BREAKER_PORT, .pin = BREAKER_PIN_5V_BREAKER_PIN}) == Status::OK);
  M0BSP_CHECK(bsp_sw_vcc.init({.port = BREAKER_PIN_VCC_BREAKER_PORT, .pin = BREAKER_PIN_VCC_BREAKER_PIN}) == Status::OK);
  bsp_led.reset();
  bsp_sw_5v.reset();
  bsp_sw_vcc.reset();


  /* ---- 滚轮 SA/SB：4 倍频；A/B 双边沿由 SysConfig 配好 ---- */
  M0BSP_CHECK(bsp_encoder_wheel.init({.port = KEY_PORT, .pin_a = KEY_PIN_ENCODER_SA_PIN, .pin_b = KEY_PIN_ENCODER_SB_PIN, .invert_a = kInvertWheelA, .invert_b = kInvertWheelB, .invert_dir = kInvertWheelDir}) == Status::OK);


  /* ---- EXTI 输入：SS（滚轮按下）与 KEY（独立按键），两根脚都是双边沿 ---- */
  M0BSP_CHECK(exti_encoder_sw.init({.port = KEY_PORT, .pin = KEY_PIN_ENCODER_SS_PIN}) == Status::OK);
  M0BSP_CHECK(exti_key.init({.port = KEY_PORT, .pin = KEY_PIN_KEY_PIN}) == Status::OK);


  /* ---- 输入设备：滚轮（SA/SB + SS）与独立 KEY ---- */
  M0BSP_CHECK(device_wheel.init() == Status::OK); // 内部会初始化 SS 的 DeviceKey
  M0BSP_CHECK(device_key.init() == Status::OK);


  /* ---- CAN：经典 CAN 1 Mbps（位时序/滤波器/中断源由 SysConfig 配置） ---- */
  M0BSP_CHECK(bsp_can.init({.inst = MCAN0_INST}) == Status::OK);
}
