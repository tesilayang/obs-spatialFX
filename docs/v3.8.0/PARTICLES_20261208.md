# OBS Spatial FX 3.8.0 粒子与窄屏 FX 修订

2026-12-08，同版本覆盖安装。验收平台为 Windows x64、OBS 33.0.1、D3D11、AMD Ryzen 7 5800X 和 Radeon RX 6900 XT。

## 操作和画面

| 入口 | 使用方法 |
|---|---|
| FX 页顶「粒子与生成 · 独立对象」 | 展开后直接勾选类型。可在空舞台生成，也可指定跟随的素材。同类对象可用加号继续添加。 |
| 素材 FX 卡片中的「粒子与生成」 | 勾选粒子后直接展开参数。生成范围可超过素材轮廓，跟随该素材实例的位姿、缩放和透明度。关闭图层粒子组会暂停整组。 |
| 已有粒子 | 取消勾选会暂停绘制并保留设置。菱形按钮定位时间轴，删除按钮移除对象。 |

火焰采用柔边底部、热核、冷色外焰和相邻的上升火舌，沿用项目旧火焰的热度与颜色关系。新增十字闪光的四向尖芒、散光灯的柔焦光斑、霓虹心形的发光管线。三种效果均为程序化绘制，复用现有粒子批绘和纹理缓存。每舞台最多 16 个生成器，每个粒子生成器最多 512 个粒子，前后侧共享数量。

## 修复依据

- 旧版粒子卡片把没有父控件的参数区设为可见，再加入布局。旧版 OBS 实测捕获到一次无名称顶层 QWidget 显示。现版在显示前确定父控件，只替换受影响的粒子类型行；折叠面板跳过参数求值。
- 修复前，火焰数值行高 22 逻辑像素，内部编辑区高 8 像素，当前字体高 18 像素。现版按字体计算最小行高。实测行高 26、可绘文字区高 20、字体高 18，行间距仍为 1。窄屏时滑条缩短，长表单换行，渐变操作单独成行。
- 图层粒子写入独立的 `owner_instance_id`。既有全局对象继续使用可选的 `target_instance_id`。复制图层会复制其粒子与关键帧并分配新身份，删除图层时移除该实例拥有的粒子。

## 专项验收

| 项目 | 状态 | 记录 |
|---|---|---|
| 构建与覆盖安装 | PASS | MSVC 编译插件及安装器。系统安装后，OBS 实际加载 DLL 的 SHA256 与构建一致。 |
| 模型、时间轴、粒子及面板测试 | PASS | 6 个 CTest 全部通过，包括复制与删除、锁定、组停用、序列化和多实例。 |
| 窄屏与临时窗口 | PASS | 290、360、520 三档宽度，分别有 266、336、496 像素内容区，所有横向滚动范围为零。每档检查 52 个数字框。两种粒子入口都用实际 Qt 控件添加，顶层窗口 Show 事件为零。 |
| 图层／全局粒子和常规 FX 卡片 | PASS | 图层组关闭后保留实例；重新开启后舞台输出变化。普通 FX 的筛选、卡片叠放、页顶常驻和滚动正常。 |
| 重启恢复 | PASS | 正常退出后重新启动 OBS 并打开原测试场景，两个生成器的身份、归属和完整序列化参数与关闭前一致。 |
| 火焰、十字闪光、散光灯、霓虹心形 | PASS | 四种效果默认值均有半透明边缘，不同时刻输出变化，透明度为 0 时没有残留。实际输出已保存 PNG。 |
| 本机资源抽样 | PASS | 1920×1080，60 fps，一层移动角色。基线和四效果同时启用分别采样 15 秒，各渲染 901 帧，跳帧均为 0。OBS 平均帧渲染时间 0.546 → 0.771 ms，进程 CPU 0.49% → 0.53%，末次内存 1106.26 → 1106.48 MiB。 |
| 功率、其他机器 | NOT RUN | 本次采集 OBS 统计，未测整机功率、编码推流或其他硬件。 |

## 复核

在项目根目录执行以下命令。本次使用的 QA 驱动仅部署于隔离测试环境。OBS 截图、运行日志、测试记录、载荷清单和 SHA256 随交付包提供。

```powershell
cmd /c "tools\build.cmd 5"
third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe --test-dir build -R 'spatial-(fx-panel-scroll|v380-particles|v380-integration-model|timeline-object|editor-timeline|v380-gradient)$' --output-on-failure
powershell -NoProfile -File work/v3.8.0/implementation/install.ps1 -Label particle-fx/install-verified
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/v3.8.0/particle-fx/verified-bridge
python tests/v380_particle_dock.py work/v3.8.0/particle-fx/verified-bridge work/v3.8.0/particle-fx/dock-verified
python tests/v380_particle_optics.py work/v3.8.0/particle-fx/verified-bridge work/v3.8.0/particle-fx/optics-verified
python tests/v380_fx_cards.py work/v3.8.0/particle-fx/verified-bridge work/v3.8.0/particle-fx/cards-verified
```

完整文件差异见 `PAYLOAD_MANIFEST.json` 中的 `changedSincePreviousSource`。主要修改集中在 `src/fx_panel.cpp`、`fx_layout.hpp`、`gradient_editor.cpp`、`generators_panel.*`、`procedural_source.*`、`particle_renderer.*`、模型、舞台和时间轴，以及对应的专项测试。
