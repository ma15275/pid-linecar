/**
  ******************************************************************************
  * @file    main.c
  * @brief   循迹小车控制骨架（待填）
  *
  * 说明：
  *   这是学习用的骨架，不是能直接编译的工程。
  *   真正写的时候用 CubeMX 生成一份，然后把 USER CODE 段里的内容搬过去。
  *   CubeMX 生成的部分（MX_xxx_Init、SystemClock_Config）不要手写。
  ******************************************************************************
  */

#include "main.h"

/* ======== 可调参数：都放最上面，方便现场改 ======== */
#define SENSOR_ACTIVE_LEVEL   GPIO_PIN_RESET   /* 黑线输出低电平；反了就改 SET */
#define PWM_MAX               999
#define BASE_SPEED            620              /* 直行基准速度 */
#define MIN_SPEED             320              /* 保底速度，太低电机不转 */

#define KP                    85
#define KD                    35

/* ======== 状态 ======== */
static int16_t last_error = 0;
static int8_t  last_dir   = 0;    /* 0=直行 1=偏右 2=偏左 */

/* ======== 5 路红外：返回位图，bit0=最左 ======== */
static uint8_t LineSensor_Read(void)
{
  uint8_t s = 0;
  if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_4)  == SENSOR_ACTIVE_LEVEL) s |= (1 << 0);
  if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_5)  == SENSOR_ACTIVE_LEVEL) s |= (1 << 1);
  if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0)  == SENSOR_ACTIVE_LEVEL) s |= (1 << 2);
  if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1)  == SENSOR_ACTIVE_LEVEL) s |= (1 << 3);
  if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_10) == SENSOR_ACTIVE_LEVEL) s |= (1 << 4);
  return s;
}

/* ======== 位图 → 误差（-2 ~ +2） ======== */
static int16_t LineSensor_Error(uint8_t s, uint8_t *count)
{
  int16_t error = 0;
  uint8_t c = 0;

  if (s & (1 << 0)) { error -= 2; c++; }
  if (s & (1 << 1)) { error -= 1; c++; }
  if (s & (1 << 2)) { error += 0; c++; }
  if (s & (1 << 3)) { error += 1; c++; }
  if (s & (1 << 4)) { error += 2; c++; }

  /* TODO: 归一化——多探头压线时除以数量，避免误差跳变 */
  if (count) *count = c;
  return error;
}

/* ======== 电机输出：左减右加 ======== */
static void Motor_Set(int32_t left, int32_t right)
{
  if (left  < 0)   left  = 0;
  if (left  > PWM_MAX) left  = PWM_MAX;
  if (right < 0)   right = 0;
  if (right > PWM_MAX) right = PWM_MAX;

  /* 方向脚：TB6612 的 AIN1=1 AIN2=0 是前进 */
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_RESET);

  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, left);
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, right);
}

/* ======== 循迹主任务：建议放到 10ms 定时器中断里 ======== */
void LineFollow_Task(void)
{
  uint8_t  s     = LineSensor_Read();
  uint8_t  count = 0;
  int16_t  error = LineSensor_Error(s, &count);

  /* 丢线：按上次偏向找线 */
  if (count == 0) {
    if (last_dir == 1)      Motor_Set(MIN_SPEED, BASE_SPEED);
    else if (last_dir == 2) Motor_Set(BASE_SPEED, MIN_SPEED);
    else                    Motor_Set(0, 0);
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

/* ======== 主循环（CubeMX 生成后保留 USER CODE 段） ======== */
int main(void)
{
  HAL_Init();
  SystemClock_Config();

  /* TODO: MX_GPIO_Init / MX_TIM2_Init / MX_USART1_UART_Init */

  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);

  /* TODO: 启动 10ms 定时器中断，在回调里调 LineFollow_Task() */

  while (1)
  {
    /* 空着，控制逻辑交给中断 */
  }
}

/* ======== 定时器回调：10ms 一次 ======== */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM3) {
    LineFollow_Task();
  }
}
