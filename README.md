# PID 循迹小车（我的练习仓库）

照着 GitHub 上的开源项目，一点点搭起来的循迹小车工程。

- 主控：STM32F103C8T6 / RCT6
- 库：HAL（CubeMX 生成）
- 传感器：5 路红外循迹
- 驱动：TB6612 / L298N
- 控制：位置式 PD（先不加 I）

## 进度

- [x] 收集参考项目
- [x] 整理硬件清单
- [x] 写完 PID 笔记
- [ ] CubeMX 建工程
- [ ] 单电机 PWM 跑通
- [ ] 5 路红外读数正常
- [ ] 闭环循迹
- [ ] 加编码器测速

## 参考项目

| 项目 | 用途 |
|---|---|
| [weneedsave/stm32-line-following-car](https://github.com/weneedsave/stm32-line-following-car) | HAL + PD，主参考 |
| [errorCar/stm32_rct6](https://github.com/errorCar/stm32_rct6) | 完整 PID 写法 |
| [wh1t3zz55/STM32-Infrared-tracking-vehicle](https://github.com/wh1t3zz55/STM32-Infrared-tracking-vehicle) | 标准库版本，看工程结构 |

## 目录

```
Core/Src/main.c     控制主循环骨架（待填）
docs/               硬件清单、PID 笔记、调试记录
```

## 注意

这个仓库是**学习笔记 + 代码骨架**，不是能直接编译的完整工程。
真正的工程会用 CubeMX 生成，然后把这些逻辑搬进 `Core/Src/main.c`。
