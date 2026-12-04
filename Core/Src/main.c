/**
  ******************************************************************************
  * @file    main.c
  * @brief   6 路模拟灰度循迹小车控制骨架（STM32F103C8T6 + TB6612）
  *
  * 和数字版的区别只有"读传感器"这一层：
  *   数字版：HAL_GPIO_ReadPin() 直接得到 0/1
  *   模拟版：ADC + DMA 采到 0~4095，自己跟阈值比出 0/1
  * 误差计算、PD、电机输出全部不变。
  *
  * 引脚（详见 docs/6路灰度-配置.md）：
  *   灰度 1~6 : PA4 PA5 PA6 PA7 PB0 PB1   → ADC1_IN4 ~ IN9
  *   左电机   : PWMA=PA0(TIM2_CH1)  AIN1=PB12  AIN2=PB13
  *   右电机   : PWMB=PA1(TIM2_CH2)  BIN1=PB14  BIN2=PB15
  *   使能     : STBY=PB11（拉高才工作）
  ******************************************************************************
  */

#include "main.h"
#include <stdio.h>   /* snprintf，只给调试打印用；不打印可以删 */

/* ======== 可调参数 ======== */
#define SENSOR_COUNT          6

/* 12 位 ADC，满量程 0~4095。这个值必须实测后改，见文档第 4 节 */
#define GRAY_THRESHOLD        2000

/* 黑线读数比白底低就写 1；如果你的模块反了（黑线电压更高）改 0 */
#define GRAY_BLACK_IS_LOW     1

#define PWM_MAX               999
#define BASE_SPEED            600
#define MIN_SPEED             300

#define KP                    40
#define KD                    25

/* CubeMX 生成的句柄 */
extern ADC_HandleTypeDef  hadc1;
extern UART_HandleTypeDef huart1;   /* 只用于调试打印，没开串口就删掉这两行 */

/* ======== ADC 采样缓冲：DMA 自动往里写，永远是最新值 ======== */
static volatile uint16_t adc_buf[SENSOR_COUNT] __attribute__((aligned(4)));

/* 权重：中心对称，3 号 4 号之间为 0 */
static const int8_t SENSOR_W[SENSOR_COUNT] = { -5, -3, -1, +1, +3, +5 };

/* ======== 状态 ======== */
static int16_t last_error = 0;
static int8_t  last_dir   = 0;    /* 0=直行 1=偏右 2=偏左 */

/* ======== 传感器初始化：校准 + 启动 DMA ======== */
void Gray_Init(void)
{
  HAL_ADCEx_Calibration_Start(&hadc1);   /* F1 必须校准，否则零点漂 */
  HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buf, SENSOR_COUNT);
}

/* ======== 读原始值（调试用） ======== */
uint16_t Gray_Raw(uint8_t i)
{
  return (i < SENSOR_COUNT) ? adc_buf[i] : 0;
}

/* ======== 6 路模拟量 → 位图 ======== */
static uint8_t Gray_ReadMask(void)
{
  uint8_t s = 0;

  for (uint8_t i = 0; i < SENSOR_COUNT; i++)
  {
#if GRAY_BLACK_IS_LOW
    if (adc_buf[i] < GRAY_THRESHOLD) s |= (uint8_t)(1u << i);
#else
    if (adc_buf[i] > GRAY_THRESHOLD) s |= (uint8_t)(1u << i);
#endif
  }

  return s;
}

/* ======== 打印 6 路原始值（校准阈值时用，PA9 接 USB-TTL 的 RX） ======== */
void Gray_DebugPrint(void)
{
  char line[64];
  int n = snprintf(line, sizeof(line), "%4u %4u %4u %4u %4u %4u\r\n",
                   adc_buf[0], adc_buf[1], adc_buf[2],
                   adc_buf[3], adc_buf[4], adc_buf[5]);
  HAL_UART_Transmit(&huart1, (uint8_t *)line, (uint16_t)n, 10);
}

/* ======== 位图 → 误差（-5 ~ +5，已归一化） ======== */
static int16_t Gray_Error(uint8_t s, uint8_t *count)
{
  int16_t sum = 0;
  uint8_t c = 0;

  for (uint8_t i = 0; i < SENSOR_COUNT; i++)
  {
    if (s & (1u << i))
    {
      sum += SENSOR_W[i];
      c++;
    }
  }

  /* 6 路间距小，过弯常有多路同时压线，必须除以数量，否则误差跳变 */
  if (c > 1)
  {
    sum = sum / c;
  }

  if (count) *count = c;
  return sum;
}

/* ======== 电机输出：左减右加 ======== */
static void Motor_Set(int32_t left, int32_t right)
{
  if (left  < 0)       left  = 0;
  if (left  > PWM_MAX) left  = PWM_MAX;
  if (right < 0)       right = 0;
  if (right > PWM_MAX) right = PWM_MAX;

  /* TB6612：AIN1=1 AIN2=0 前进；BIN1=1 BIN2=0 前进 */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_RESET);

  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, left);
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, right);
}

static void Motor_Stop(void)
{
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0);
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, 0);
}

/* ======== 循迹主任务：放在 10ms 定时器中断里 ======== */
void LineFollow_Task(void)
{
  uint8_t  s     = Gray_ReadMask();
  uint8_t  count = 0;
  int16_t  error = Gray_Error(s, &count);

  /* 丢线：按上次偏向找线 */
  if (count == 0)
  {
    if (last_dir == 1)      Motor_Set(MIN_SPEED, BASE_SPEED);
    else if (last_dir == 2) Motor_Set(BASE_SPEED, MIN_SPEED);
    else                    Motor_Stop();
    return;
  }

  /* PD */
  int16_t derivative = error - last_error;
  int32_t correction = (int32_t)KP * error + (int32_t)KD * derivative;

  int32_t left  = BASE_SPEED - correction;
  int32_t right = BASE_SPEED + correction;

  /* 保底速度 */
  if (left  < MIN_SPEED) left  = MIN_SPEED;
  if (right < MIN_SPEED) right = MIN_SPEED;

  Motor_Set(left, right);

  if (error > 0)      last_dir = 1;
  else if (error < 0) last_dir = 2;
  else                last_dir = 0;

  last_error = error;
}

/* ======== 主循环 ======== */
int main(void)
{
  HAL_Init();
  SystemClock_Config();

  /* TODO: MX_GPIO_Init(); MX_DMA_Init(); MX_ADC1_Init();
           MX_TIM2_Init(); MX_TIM3_Init(); MX_USART1_UART_Init(); */

  /* STBY 拉高，否则 TB6612 不输出 */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_SET);

  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);

  Gray_Init();                        /* 校准 ADC + 开 DMA */
  HAL_TIM_Base_Start_IT(&htim3);      /* 10ms 控制节拍 */

  while (1)
  {
    /* 控制逻辑在 TIM3 中断里；想调阈值就在这里定期调 Gray_DebugPrint() */
  }
}

/* ======== 10ms 回调 ======== */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3)
  {
    LineFollow_Task();
  }
}
