# APP V0.10 压力传感器开关与语音只接收

## 压力开关

- 设置新增“压力传感器 / Pressure sensor”，默认开启；从schema1～5恢复的设置也默认开启。未取得压力量程/输出/停水阈值，`APP_PRESSURE_CONFIGURED=0`，开启时仍禁止启动并提示待标定。
- 关闭只跳过未标定、压力异常和停水三项压力判断。水温有效性/采样时效、显示就绪、逻辑开关、最短/总运行时间等规则仍执行；所有按键、水流、H863入口共用控制层判断。
- 主页压力图标变灰，“水压信号”值为“已关闭 / Off”，不伪造正常压力。ADC仍采样并在日志保留；开关不会修改输入有效标记。恢复开启即恢复压力门槛，故障消失不自动续泵。
- 运行中不能编辑保存；先停止，再设置、确认。外部设置保存成功才生效，失败保持原值；schema6 bit7=关闭，32字节负载及外部分区不变。降级到V0.9不认识schema6，见external-settings.md。

## 语音只接收

离线CI-73T1使用USART2，PA2原为MCU TX、PA3为MCU RX；保留现有115200 8N1。没有语音协议/命令表，不猜测数据含义，不凭收到字节启动水泵。

本版APP在`HAL_UART_MspInit`的USART2 USER CODE 0覆盖`huart->Init.Mode=UART_MODE_RX`，该函数在HAL的`UART_SetConfig`、使能UE之前执行。在USER CODE 1将PA2设为模拟输入、无上下拉，使其高阻；PA3保留AF7接收。生成区虽然仍写TX_RX，实际首次初始化在配置寄存器前已覆盖为RX。不能只在`MX_USART2_Init 2`中事后改模式，那样会先启用TX。

`MX_USART2_Init 2`调用`AppVoice_Init`，明确清TE/TXEIE/TCIE，再开接收及错误中断。独立APP模块只读SR/DR，256字节中断队列；主循环及绘图/显示恢复/设置保存合作点有界消费，100ms内只记录前24字节HEX，其余用omitted计数，UART错误和队列溢出单独统计。打印到UART5，绝不回发USART2；没有协议包边界假设。启动早于STM32初始化的数据无法保证完整捕获，调试预览也不是完整串口抓包。

例如：`[VOICE][RX] hex=AA 55 ... bytes=... omitted=... total=... errors=... drops=...`。errors/drops用于判断丢失；纯RX没有收到数据时不会周期打印。

APP与HWTEST的编译来源分离。此RX-only修正仅作用APP，未更改HWTEST V0.16行为。不要用测试固件验收本项。

## CubeMX后续保持方法

本版已经通过USER CODE覆盖生效，当前可直接烧录，不要求先操作CubeMX；IOC未改。以后用户手动调整时：

1. 打开当前STM32F429IGT6.ioc，Connectivity → USART2，保留Asynchronous。
2. Parameter Settings → Basic Parameters → Data Direction/Transfer Direction，选择Receive Only（部分版本文字为Only Receive），保留115200、8 Bits、None parity、1 stop bit、无硬件流控。
3. PA3保留USART2_RX；PA2取消USART2_TX，设置为Analog且No pull。USART1/H863、USART3/TDS和UART5日志不动。
4. USART2不添加DMA。NVIC页USART2 global interrupt保持不勾选，APP模块会自行开启；当前中断入口在product_voice.c中，避免Cube再生成同名入口。
5. Project Manager → Code Generator → Keep User Code when re-generating开启，保存后Generate Code。随后核对USER CODE覆盖及AppVoice_Init仍在，并重新构建APP。

标准UART空闲高本身不等于有效语音命令。此次取消MCU TX驱动可排除这一条软件驱动路径，但不能证明它就是异响根因，也不能保证语音模块上电自响消失；模块上电程序、误识别或供电仍需结合实测分析。若仍异响，下一步对照只断开“MCU PA2→语音RX”这一根线、保留模块TX→PA3及共地，观察冷上电与MCU复位，结合VOICE日志区分，不凭主控日志断言模块已复位。
