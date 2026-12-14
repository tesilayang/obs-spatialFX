# OBS Spatial FX v3.8.1 · 时间轴与参数操作

基于 v3.8.0，2026-12-12。

## 镜头页宽度与舞台 FX 卡片

- `src/dock.cpp`、`src/editor.cpp`：镜头页按按钮文字、时间框和参数控件计算最小宽度。页面和 OBS 外框同步限制，预留纵向滚动条与边距。缩窄时保留时间轴平移。
- `src/editor.hpp`、`src/editor_timeline.cpp`：窄时间轴按字宽跳过相撞的刻度标签；FX 菱形入口定位并展开目标轨道。
- `src/fx_panel.cpp`：舞台与素材共用标题栏、移除按钮、组图标、子卡片、勾选行、参数和动画入口。未启用的黑边收起参数，支持搜索和仅看已启用。
- `src/model.*`、`src/timeline_object.cpp`、`src/fx_stage.hpp`：保存舞台组开关，关闭组暂停黑边并保留参数和动画；原工程默认开启组。
- `tests/obs_qa_driver.cpp`、`tests/fx_panel_ui_tests.cpp`：检查原生 Dock 缩放、组开关和动画定位。`tools/package_v381.py` 与 `BUILDING.md` 按同版本覆盖规则更新。

## 追加修复 · stage-fix

- `src/model.*`、`src/timeline_object.*`、`src/fx_stage.hpp`：黑边使用独立轨道、锁定和动画。存档沿用 composite 中的 widescreenProgress，读取时分离，卡片导入状态单独记录。
- `src/fx_panel.*`、`src/editor.cpp`、`src/editor_objects.cpp`：添加后即显示轨道及进度，取消启用保留编辑，卡片和轨道都可确认删除，支持撤销。
- `src/editor_timeline.cpp`：Alt 平移，Shift 不平移。`src/dock.cpp` 按编辑器内容最小宽度与滚动条宽度调整镜头页下限。
- 补充 `tests/editor_timeline_tests.cpp`、`tests/fx_stage_tests.cpp`、`tests/v380_integration_model_tests.cpp`、`tests/obs_qa_driver.cpp` 和 `tools/package_v381.py`。

## 首次交付

- `src/hover_help.hpp`：插件范围内拦截数字框和参数滑条的滚轮，保留上下键、输入、拖动和页面滚动。
- `src/editor_timeline.cpp`、`src/editor.hpp`：同屏最多十行，展开的参数逐行计数。滚轮浏览轨道，Ctrl 围绕鼠标缩放，Alt 平移时间。时间刻度与对象名称固定。首次点击即可展开摄像机与合成轨。
- `src/editor.cpp`、`src/editor_help.cpp`：当前秒数用于定位，目标秒数单独输入。对象行移动同一时刻的整组帧，参数行移动单个参数。目标冲突时整次取消；位置、对象或相关轨道锁定时禁用。复用原有关键帧数据与撤销历史。
- `src/fx_panel.cpp`：舞台转场与画幅使用同级素材卡片样式，保留 21:9 黑边开关、进度及折叠。
- `CMakeLists.txt`、`installer/setup.*`、`src/plugin.cpp`、`src/dock.cpp`、`src/project/project_obs.cpp`：更新版本。新增测试见 `tests/editor_timeline_tests.cpp`、`tests/obs_qa_driver.cpp`。
