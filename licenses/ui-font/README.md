# 中文界面字库

界面使用 Noto Sans CJK SC Regular 的有限字形子集，遵守同目录的 SIL Open Font License 1.1。
来源：https://github.com/notofonts/noto-cjk/blob/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf
获取日期：2026-11-19。字体原件不加入工程，生成数据记录原件SHA256。

`tools/generate_ui_font.py` 使用 Pillow，将 HardwareTest 的 UTF-8 字符串和基本 ASCII
生成 `Core/Inc/ui_font_data.h`。UI 字高24像素，汉字步进20像素，ASCII步进12像素。
通用绘图位于 `Core/Src/ui_text.c`，无测试应用依赖，未来正常应用可复用。
增加中文界面文字后须重新生成字形；未知字符用问号占位。串口载荷不按中文编码猜测解码。

正式APP使用独立的`Applications/ProductApp/product_font_data.h`，不携带测试界面字库。
生成命令：`python tools/generate_ui_font.py <NotoSansCJKsc-Regular.otf> --application ProductApp --output Applications/ProductApp/product_font_data.h`。
两类字库由`ui_text.c`按构建类型选择，均遵守本目录OFL许可。

正式APP主页与设置页现使用独立抗锯齿资源 `Applications/ProductApp/product_graphics_data.h`：
`python tools/generate_product_graphics.py <NotoSansCJKsc-Regular.otf>`。
字形保持字体比例字距，以4位覆盖率混合到RGB565；只生成实际文案、基本ASCII和数字子集。
资源同时包含原创几何线条图标，生成器、字体SHA256和确定性参数均保留。
渲染器 `product_graphics.c` 仅进入APP构建，不改变HWTEST现有字库。
旧APP 1位子集保留供兼容，当前新主页与设置页不再使用它。
