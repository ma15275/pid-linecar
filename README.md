# PID 循迹小车（我的练习仓库）

照着 GitHub 上的开源项目，一点点搭起来的循迹小车工程。

- 主控：STM32F103C8T6（蓝丸）
- 库：HAL（CubeMX 生成）
- 传感器：6 路模拟灰度循迹（ADC 采样）
- 驱动：TB6612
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
Core/Src/main.c     6 路灰度控制骨架
docs/6路灰度-配置.md 引脚、CubeMX 配置、调参起点（先看这个）
docs/               硬件清单、PID 笔记、调试记录
```

## 注意

这个仓库是**学习笔记 + 代码骨架**，不是能直接编译的完整工程。
真正的工程会用 CubeMX 生成，然后把这些逻辑搬进 `Core/Src/main.c`。

## 推到我自己的 GitHub

这个仓库现在只在本地。想传到 GitHub 上，按顺序来：

**1. 先把身份改成自己的**（现在用的是占位身份 `GitHub 练习`）

```powershell
git config user.name  "你的名字"
git config user.email "你的邮箱"
```

**2. 网页新建一个空仓库**——不要勾 "Add a README file"

**3. 关联并推送**

```powershell
git remote add origin https://github.com/你的用户名/仓库名.git
git push -u origin main
```

**4. 弹窗输用户名 + PAT**（不是账号密码，生成方法见 `../00-从这里开始.md` 2.2）

> 推送前先 `git status` 扫一眼，确认没把密码、密钥、`Drivers/` 里的大文件带上去。

