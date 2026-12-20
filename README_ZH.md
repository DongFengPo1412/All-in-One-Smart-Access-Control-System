# Three-Mode Access Control Prototype

STM32F103 主控、K210 人脸协处理与 RFID／指纹模块组成的课程门禁原型。

**简体中文** · [English](README.md) · [日本語](README_JA.md)

**深入阅读：** [技术说明](docs/technical-notes.zh-CN.md) · [部署与操作](docs/setup.zh-CN.md)

系统把刷卡、指纹和人脸作为三条可独立触发的通行路径，由 STM32 处理菜单、凭证、显示和舵机动作。K210 使用现成 KPU 模型完成检测、对齐与特征比对；指纹特征提取和搜索由 AS608 模块执行。工程价值在外设协议、状态交互和跨设备集成，不是三种特征联合训练或三因素同时认证。

## 系统结构

```mermaid
flowchart LR
    Card[RFID卡] --> RC[MFRC522 软件SPI]
    RC --> MCU[STM32F103C8T6]
    Finger[指纹] --> AS[AS608 USART1]
    AS --> MCU
    Camera[摄像头] --> KPU[K210 检测对齐与比对]
    KPU -->|UART1到USART2 ASCII 1| MCU
    MCU --> Servo[TIM4舵机]
    MCU --> OLED[OLED与四键菜单]
    MCU --> Flash[四个UID槽]
```

主机按分支轮询而非并发执行全部认证；任一路径成功可调用相同开锁函数。K210 的结果是单字节事件，不是带身份、校验和防重放的鉴权协议。

## 功能与具体实现

| 功能 | 当前工程 |
| :--- | :--- |
| RFID开锁 | 请求卡片、一级防冲突读取4字节UID，与四个登记槽比较。 |
| 指纹开锁／管理 | USART1 57600，模块内采图、特征生成、两次采集配准、模板存取和搜索；开锁分数严格大于100。 |
| 人脸开锁／登记 | K210 YOLO2接口检测、五点仿射对齐、特征编码与库比较；最高分严格大于80时发送`1`，本板按键登记到SD。 |
| 交互与存储 | OLED 四键菜单。卡片和指纹登记须先确认目标槽位（0–3）。UID 存入 STM32 Flash，人脸特征存入 SD 卡，指纹模板存入模块。 |
| 锁体演示 | TIM4_CH4两档PWM，开锁后阻塞等待3000 ms再复位；舵机模拟机构。 |

[协议、定时公式和调用关系](docs/technical-notes.zh-CN.md)。没有活体检测、加密凭证、双因素策略、防拆报警或安全等级评估的完成证据。

## 展示与验证范围

![课程门禁实物台架](docs/images/demo_hardware_rig.png)

[历史课程演示](https://www.bilibili.com/video/BV1qi3UzGEwH)与仓库照片展示样机；不据此声称小于100 ms、FAR／FRR或长期可靠性。

STM32 固件通过 ARM GCC 13.3（`-Os`）编译和链接（text 20,344 B，data 128 B，bss 4,776 B）。WebAssembly 测试覆盖 8 项 ACK 解析、15 项事件、登记与删除状态检查、串口空闲间隔前后的接收重装，以及 AS608 记事本 16 个页号的写入校验和。K210 脚本通过语法检查。

开锁页长按按键时，主循环仍检查卡片、人脸事件和 AS608 应答。若轮询时已到 2 秒期限且缓冲区有有效应答，系统丢弃该应答，从采图开始重试一次。无有效应答或重试仍超时，指纹通道停用至下次启动。GCC 构建通过 `__io_putchar` 将 `printf` 输出到 USART3。

## 快速开始

1. 按[实际引脚表](docs/setup.zh-CN.md#hardware)接线；指纹是USART1，USART3为调试口。
2. 用STM32CubeIDE导入`STM32_Project`，先核对工具链、Flash占用和接收中断，再构建／下载。
3. K210需兼容Maix固件、摄像头、LCD、SD、三份模型及`/sd/data.txt`。模型说明指出需按设备机器码获取匹配加密模型。
4. 用[分设备操作步骤](docs/setup.zh-CN.md)分别测试，不将两块板的程序合并烧录。

`.ioc`没有记录现有外设与72 MHz配置，直接重新生成会与手写工程不一致。

## 当前限制与后续

开锁页只处理收到不足 1 秒的人脸事件，每条仅生效一次，离开该页即清除待处理事件。删除指纹仅在 AS608 返回 `0x00` 时显示成功，模块拒绝和未收到有效应答分别提示。

程序链接区已限制为 36 KiB，以保留原 RFID UID 页；没有原子事务、掉电恢复或磨损均衡。K210 远程登记／清除路径仍未接通。后续核查 UART 时序、掉电行为、管理员权限与模型复现，再做定量识别／安全测试。[完整限制](docs/technical-notes.zh-CN.md#implementation-status)

## 团队与许可

历史文档列出的成员为 **刘超然、袁山林、陈高峰**。本页介绍团队系统；细化个人模块贡献需结合成员记录确认，不能把模块内部指纹算法、预训练模型或现成驱动都归于个人独立实现。

仓库应用许可见[MIT](LICENSE)。ST HAL/CMSIS、带原作者说明的外设／Flash代码、Maix/KPU和加密模型分别保留其来源条件。[技术说明](docs/technical-notes.zh-CN.md) · [部署与操作](docs/setup.zh-CN.md)

## 维护修订（2026-10）

修复指纹二进制应答的有界长度、地址和累加校验检查；仅 USART1 启用 IDLE 中断来划分指纹帧，ISR 发布独立快照和 16 位长度。USART2 每接收一个 K210 字节就重新挂接接收，并尝试非阻塞回送确认。AS608启动最多尝试5次，缺席时保留人脸/卡片路径并禁用指纹操作。

[8 项 ACK 解析测试](tests/as608_packet_test.c)经 Clang 编译为 WebAssembly 后在 Node.js 中运行，覆盖有效帧、截断帧、地址错误、校验和错误及载荷长度检查。
