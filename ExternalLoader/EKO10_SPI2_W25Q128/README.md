# EKO10 SPI2 W25Q128 外部加载器 V0.1

供STM32 ST-LINK Utility V4.6.0使用的独立RAM ELF（.stldr），不加入APP或HWTEST，也不是内部Flash的Bootloader。已编译及主机模型验证；Utility实际加载和板上读写待验。

- STM32F429IG，PB12 CS/PB13 SCK/PB14 MISO/PB15 MOSI，SPI2 mode0、MSB、8位、1MHz。
- Init切换HSI16MHz，关闭SysTick/中断，停DMA/LTDC，PC6阀/PC8泵锁低；调试暂停冻结看门狗，执行中喂IWDG。测试完成必须复位/重新上电应用。
- 设备映射给PC工具的地址90000000～90FFFFFF，芯片偏移0～FFFFFF；不是CPU可直接读的映射区。数据统一通过Read/SPI读取。
- 传统接口Init/Read/Write/SectorErase，成功1/失败0；页拆分，擦写结束精确读回，自带超时及范围检查。LoaderStatus四字为错误/地址/期望/实际。
- 不改状态保护，不自动解锁，不导出MassErase。首版不导出可选Verify/CheckSum：旧文档3参Verify与新样例4参及padding规则不同，先使用强制写后读回+PC文件比较，避免未经Utility实测的可选ABI。
- 代码从20000004执行，Dev_Inf独立信息段200B放0地址；无中断向量/启动运行库依赖，不向内部Flash写入。信息段是工具元数据，不应手动烧到地址0。

构建：`./ExternalLoader/EKO10_SPI2_W25Q128/build.ps1 -OutputRoot <F盘输出目录>`。使用现有STM32 ARM GCC；独立于APP/HWTEST的CMake构建。主机测试见tests/external_loader，完整tools/test.sh包含该组。

ST接口依据：UM0892 Rev24第2.2.6/3.9节；UM2237 Rev31第2.3节；STMicroelectronics/stm32-memory-loaders main参考commit c5e1ecba29d9a93cec5fbb76ff4bae8e46bea042中的Dev_Inf.h、Loader_Src.c、Target.icf。结构依据官方文档重新实现，未复制官方驱动。官方资料获取于2026-11-25，参考文件及哈希存F项目实施记录。
