/**
  ******************************************************************************
  * @file    main.c
  * @brief   6 路灰度循迹小车控制骨架（STM32F103C8T6 + TB6612）
  *
  * 说明：
  *   这是学习用的骨架，不是能直接编译的工程。
  *   真正写的时候用 CubeMX 生成一份，然后把 USER CODE 段里的内容搬过去。
  *   CubeMX 生成的部分（MX_xxx_Init、SystemClock_Config）不要手写。
  *
  * 引脚（详见 docs/6路灰度-配置.md）：
  *   灰度 1~6 : PA4 PA5 PA6 PA7 PB0 PB1   （同时是 ADC1_IN4~9，以后换模拟不用改线）
  *   左电机   : PWMA=PA0(TIM2_CH1)  AIN1=PB12  AIN2=PB13
  *   右电机   : PWMB=PA1(TIM2_CH2)  BIN1=PB14  BIN2=PB15
  *   使能     : STBY=PB11（拉高才工作）
  ******************************************************************************
  */

#include "main.h"

/* ======== 可调参数：都放最上面，方便现场改 ======== */
#define SENSOR_ACTIVE_LEVEL   GPIO_PIN_RESET   /* 黑线输出低电平；反了就改 SET */
#define SENSOR_COUNT          6

#define PWM_MAX               999              /* 对应 CubeMX 里 TIM2 的 Period */
#define BASE_SPEED            600              /* 直行基准速度，约 60% 占空比 */
#define MIN_SPEED             300              /* 保底速度，再低电机可能不转 */

#define KP                    40
#define KD                    25

/* ======== 6 路灰度：从左到右 ======== */
static GPIO_TypeDef *const SENSOR_PORT[SENSOR_COUNT] = {
  GPIOA, GPIOA, GPIOA, GPIOA, GPIOB, GPIOB
};
static const uint16_t SENSOR_PIN[SENSOR_COUNT] = {
  GPIO_PIN_4, GPIO_PIN_5, GPIO_PIN_6, GPIO_PIN_7, GPIO_PIN_0, GPIO_PIN_1
};
/* 权重：中心对称，3 号 4 号之间为 0 */
static const int8_t SENSOR_W[SENSOR_COUNT] = {
  -5, -3, -1, +1, +3, +5
};

/* ======== 状态 ======== */
static int16_t last_error = 0;
static int8_t  last_dir   = 0;    /* 0=直行 1=偏右 2=偏左 */

/* ======== 读 6 路：返回位图，bit0 = 最左 ======== */
static uint8_t LineSensor_Read(void)
{
  uint8_t s = 0;

  for (uint8_t i = 0; i < SENSOR_COUNT; i++)
  {
    if (HAL_GPIO_ReadPin(SENSOR_PORT[i], SENSOR_PIN[i]) == SENSOR_ACTIVE_LEVEL)
    {
      s |= (uint8_t)(1u << i);
    }
  }

  return s;
}

/* ======== 位图 → 误差（-5 ~ +5，已归一化） ======== */
static int16_t LineSensor_Error(uint8_t s, uint8_t *count)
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

  /* 6 路间距小，过弯常有多路同时压线，必须除以数量，否则误差会跳变 */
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
  uint8_t  s     = LineSensor_Read();
  uint8_t  count = 0;
  int16_t  error = LineSensor_Error(s, &count);

  /* 丢线：按上次偏向找线，比直接停住好 */
  if (count == 0)
  {
    if (last_dir == 1)      Motor_Set(MIN_SPEED, BASE_SPEED);
    else if (last_dir == 2) Motor_Set(BASE_SPEED, MIN_SPEED);
    else                    Motor_Stop();
    return;
  }

  /* PD：误差变化量 × KD 抑制超调 */
  int16_t derivative = error - last_error;
  int32_t correction = (int32_t)KP * error + (int32_t)KD * derivative;

  int32_t left  = BASE_SPEED - correction;
  int32_t right = BASE_SPEED + correction;

  /* 保底速度，防止占空比太低电机不转 */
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

  /* TODO: MX_GPIO_Init(); MX_TIM2_Init(); MX_TIM3_Init(); */

  /* STBY 拉高，否则 TB6612 不输出 */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_SET);

  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);
  HAL_TIM_Base_Start_IT(&htim3);

  while (1)
  {
    /* 控制逻辑在 TIM3 中断里，这里空着 */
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
