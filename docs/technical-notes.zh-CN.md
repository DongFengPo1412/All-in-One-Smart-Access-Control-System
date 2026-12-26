# Three-Mode Access Control Prototype — 技术说明

**简体中文** · [English](technical-notes.en.md) · [日本語](technical-notes.ja.md) · [项目首页](../README_ZH.md)

<a id="source-map"></a>

## 源码与版本依据

| 入口／模块 | 源码与责任 |
| :--- | :--- |
| 主流程 | [main.c](../STM32_Project/Core/Src/main.c)：初始化、六页菜单、三路判定、登记与删除。 |
| 串口 | [usart.c](../STM32_Project/Core/Src/usart.c)、[中断](../STM32_Project/Core/Src/stm32f1xx_it.c)：指纹接收和人脸事件。 |
| 设备 | [AS608.c](../STM32_Project/Core/Src/AS608.c)、[RC522.c](../STM32_Project/Core/Src/RC522.c)：命令封包及寄存器读写。 |
| UI／执行 | [OLED.c](../STM32_Project/Core/Src/OLED.c)、[key.c](../STM32_Project/Core/Src/key.c)、[Servo.c](../STM32_Project/Core/Src/Servo.c)、[tim.c](../STM32_Project/Core/Src/tim.c)。 |
| 持久化 | [myflash.c](../STM32_Project/Core/Src/myflash.c)、[常量](../STM32_Project/Core/Inc/myflash.h)。 |
| 视觉 | [boot.py](../K210_Project/boot.py)、[模型限制](../K210_Project/redme.md)。 |
| 工程 | [ioc](../STM32_Project/SmartAccessControlSystem.ioc)、[链接脚本](../STM32_Project/STM32F103C8TX_FLASH.ld)、`.cproject`。 |

当前维护版在课程 `7Project` 基础上修复，不再与归档逐字节一致；照片和模型保持原样，未将不同历史版本的功能拼接。

<a id="authentication"></a>

## 三种判定的实际范围

**刷卡：** 主循环只调用`PcdRequest`、`PcdAnticoll`并比较UID。防冲突读取四字节及BCC异或校验；驱动另有选卡、CRC计算、扇区认证／读写函数，但当前开锁不调用这些来证明加密认证，也未实现完整多卡二叉树遍历。

**指纹：** MCU 封装 EF01 包头、地址、包标识、长度、命令和累加校验和。AS608 负责特征提取和搜索。两次采集分别写入缓冲区 1、2，再执行 `Match`、`RegModel` 和 `StoreChar`。每次确认只发送一次存储请求，缺少有效 ACK 时结果待核对。菜单显示操作结果，只有查询成功时串口才打印模板数。开锁搜索从 0 号槽开始，共 4 个槽，与登记菜单一致。驱动再次检查返回槽号，仅在匹配成功、槽号在 0–3 内且 `mathscore > 100` 时开锁。分数为模块给出的匹配值，不代表百分比。

**人脸：** 调用KPU YOLO2检测、关键点网络、五点仿射对齐、特征网络、`face_encode/face_compare`。代码注释称196维，但缺少网络结构／训练和输出维度核验，不扩写成自主训练或确定的余弦归一化公式。阈值是SDK得分`>80`，不是余弦0.72，也不是80%准确率。无活体、防照片和FAR／FRR实验。

K210的本地登记和加载最多使用10个命名槽。按键时须仅检测到一张人脸。完整写入并关闭文件后再更新内存列表，SD 异常或记录不完整时暂停追加，须检查后重启。参见[主机测试](../tests/test_enrollment.py)。远程A/B/C输入仍未启用。人脸事件仍为ASCII `1`，确认是尽力发送；没有身份、序号、重放防护或安全认证，不能作为实际门锁产品。

<a id="storage-actuation"></a>

## 持久化与舵机

四个UID仍保存在 `0x08009000/04/08/0C`，每槽4字节；链接程序区限制为36 KiB，保留原UID页并使代码越界在链接时失败。物理Flash仍为64 KiB，页后空间暂不分配程序。写入仅限 UID 页内对齐的地址。[槽位管理](../STM32_Project/Core/Inc/card_slots.h)拒绝将空白和删除标记登记为 UID。写入后检查 HAL 返回值并回读四个槽位。更新失败时，目标槽位和意外变动的槽位在内存中停用。再次成功登记可恢复对应槽位，重启时按 Flash 实际内容重新加载。见[槽位回归测试](../tests/card_slots_test.c)。删除卡片时 OLED 和串口报告同一结果。没有事务或掉电恢复；刷写时仍需避免工具全片擦除。



按当前72 MHz定时器时钟、PSC719、ARR1999：

```math
T=\frac{(719+1)(1999+1)}{72\times10^6}=0.020\,s,\qquad t_{high}=CCR\times10\,\mu s
```

因此CCR50/175分别为0.5/1.75 ms，不能沿用旧文档CCR500/1500或0°／90°结论。`ControlServo`等待3 s后恢复，不读取锁舌、门磁或角度反馈。

<a id="state"></a>

## 主循环与工程取舍

开锁页依次检查最新人脸事件、KEY1、卡片，未发现卡片才轮询指纹模块。KEY1 按下和松开各消抖 20 ms，松开后进入菜单，期间主循环继续执行。第 1 页为四项管理菜单，第 2 至 5 页对应卡片和指纹的添加与删除。管理页面仍等待按键松开，结果提示保留固定延时。

开锁页只处理收到不足 1 秒的人脸事件，每条仅生效一次，离开该页即清除待处理事件。删除指纹仅在 AS608 返回 `0x00` 时显示成功，模块拒绝和未收到有效应答分别提示。

修复指纹二进制应答的有界长度、地址和累加校验检查；仅 USART1 启用 IDLE 中断来划分指纹帧，ISR 发布独立快照和 16 位长度。USART2 每接收一个 K210 字节就重新挂接接收，并尝试非阻塞回送确认。AS608启动最多尝试5次，缺席时保留人脸/卡片路径并禁用指纹操作。

OLED是PB6/7软件时序，发送0x78写地址且不检查ACK；不是已配置的硬件I2C。RC522同样GPIO模拟SPI。两芯片分工不等于电气隔离，更不构成安全认证。

<a id="implementation-status"></a>

## 验证与未完成内容

STM32 固件通过 ARM GCC 13.3（`-Os`）编译和链接（text 20,144 B，data 112 B，bss 4,800 B）。WebAssembly 测试覆盖 RFID 槽位有效性和回读失败、8 项 ACK 解析、18 项事件、登记与删除状态检查、串口空闲间隔前后的接收重装，以及 AS608 记事本 16 个页号的写入校验和。K210 脚本通过语法检查及 5 项登记和 SD 读写的主机测试。 [access_events_test.c](../tests/access_events_test.c) · [uart_idle_test.c](../tests/uart_idle_test.c) · [as608_notepad_test.c](../tests/as608_notepad_test.c) · [as608_unlock_test.c](../tests/as608_unlock_test.c)

[删除菜单测试](../tests/test_delete_menu.py)覆盖进入页面后立即确认、切换槽位、循环回到 0 和两种退出操作。[应答测试](../tests/as608_unlock_test.c)模拟 HAL 的额外等待节拍与计时器回绕，检查在 1,998 ms 读到的应答有效，达到 2,000 ms 时按超时处理。

AS608 登记、存储、删除和模板计数各按 HAL 计时器的毫秒差判断单条指令的 2 秒应答期限。指纹录入时，未检测到手指会继续等待。写入前若应答超时，屏幕显示 `AS608 TIMEOUT`，本次录入取消，指纹通道停用至重启。超时检查覆盖两次采图、两次特征提取、匹配和模板生成。任一步超时均不发起存储。写入、删除或读取模板数量超时也会停用指纹通道至重启，避免将迟到的应答误认成下一条命令的结果。刷卡和人脸通道不受影响。

开锁页长按按键时，主循环仍检查卡片、人脸事件和 AS608 应答。若轮询时已到 2 秒期限且缓冲区有有效应答，系统丢弃该应答，从采图开始重试一次。无有效应答或重试仍超时，指纹通道停用至下次启动。GCC 构建通过 `__io_putchar` 将 `printf` 输出到 USART3。

`.ioc` 仅含基础RCC/NVIC，与手写72 MHz和外设配置不一致；重新生成仍不是已验证的恢复方式。构建通过不代表设备端串口时序已验证。

当前维护版在课程 `7Project` 基础上修复，不再与归档逐字节一致；照片和模型保持原样，未将不同历史版本的功能拼接。
