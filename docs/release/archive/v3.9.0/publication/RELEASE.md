## 先搭好画面，再切换镜头

[下载 Windows x64 安装包](https://github.com/tesilayang/obs-spatialFX/releases/download/v3.9.0/OBS_Spatial_FX_V3.9.0_Setup.exe) · [新手图解](https://github.com/tesilayang/obs-spatialFX/releases/download/v3.9.0/OBS_Spatial_FX_V3.9.0_Beginner_Guide.html) · [功能说明书](https://github.com/tesilayang/obs-spatialFX/releases/download/v3.9.0/OBS_Spatial_FX_V3.9.0_Manual.html) · [文字版快速上手](https://github.com/tesilayang/obs-spatialFX/releases/download/v3.9.0/OBS_Spatial_FX_V3.9.0_Guide.md)

升级前先备份 OBS 场景集合和工程，关闭 OBS 后运行安装包。重新打开 OBS，在「停靠窗口 → OBS Spatial FX」新建舞台。两本 HTML 说明书下载后都能离线翻页。新手图解内置两张练习图，跟着前 21 页就能搭出第一个画面。

### 从 v3.8.0 升级后有哪些变化

- **图层排在最上面。** 在「图层与动画」点「＋ 导入图层」，一次勾选多个素材。平面叠图时，上面的行挡住下面的行，拖动即可调整。点名称按 Delete 会先要求确认，原始来源保留。
- **摄像机有独立时间轴。** 「时间轴循环」中直接记录和拖动镜头关键帧。需要精确安排每段镜头时，从「更多 → 显示镜头片段编排」打开片段轨。旧片段和有纵深的场景继续保留。
- **机位卡片可以手动切，也可以自动轮换。** 点「增加机位」，在卡片下方展开设置。每台机位都能循环自己的动效。拖左侧手柄改变顺序，还能按固定秒数或固定 BPM 顺序或随机切换。BPM 可从节拍分析结果读取，也可手动输入。
- **过渡跟随切入的机位。** 支持硬切、黑场、白场和镜头运动，可按毫秒设置时长，也可统一设置。
- **灯光和空间更好找。** 按两步提示开启舞台灯和单灯。折叠、底板和插片都在摄像机下方的进阶区域。滚动页面时不易误改数值，舞台转场和画幅也可以按 FX 卡片管理。

**开播前请先调好镜头。预览会同步改变 OBS 直播输出。** 机位卡片修改后记得点「应用」。

### 运行与验证

Windows 10 1909+ 或 Windows 11 x64。实机验证使用 OBS 33.0.1 和 D3D11。37 项离线测试通过，开发版与安装版分别通过 76 项实机检查。未做长时间直播测试。

安装包 SHA256 为 `a73eb4bddd0ca9d79c37c316862da396c02c64899434a61f6829b6fcf4c3384c`。全部 8 个附件的校验值见 `SHA256SUMS.txt`。`Source.zip` 包含本版源代码和说明书，`Evidence.zip` 包含安装验收截图和逐项检查结果。
