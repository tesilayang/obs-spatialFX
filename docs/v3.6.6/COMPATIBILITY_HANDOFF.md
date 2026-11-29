# OBS Spatial FX v3.6.6-b 开发者交接与兼容实现指南

本文面向维护者、移植开发者和工程转换工具作者，以 v3.6.6-b 源码快照为基准。兼容实现应分别验证 OBS 能加载插件、工程能正确往返、相同时间点的可见结果一致。Windows x64、VS2022、Qt6 是参考实现工具链，OBS 33.0.1 是本版实际验收宿主。OBS 32.0.0 是构建使用的 API 头文件基线。构建依赖和开发机命令见 [构建说明](../../BUILDING.md)，交付约束见 [项目开发与交付标准](../../DEVELOPMENT_STANDARDS.md)。

## 1. 运行结构与源码入口

```mermaid
flowchart LR
    OBS[OBS 场景与来源] --> Dock[原生 Dock 和时间轴]
    Dock --> State[StageModel 编辑状态]
    State --> Save[OBS 舞台状态和工程导出]
    State --> Snapshot[发布渲染快照]
    Snapshot --> Eval[evaluateSceneAt]
    Eval --> Render[来源采集、FX、舞台合成]
    Render --> Program[OBS 舞台输出]
```

| 部分 | 实现职责 | 源码入口 |
|---|---|---|
| OBS 集成 | 模块加载、注册舞台来源、OBS 加载结束后注册原生 Dock、卸载清理 | [plugin.cpp](../../src/plugin.cpp)、[stage.cpp](../../src/stage.cpp) |
| 镜头与动画 | 枚举和导入来源、编辑基础布局、轨道与曲线、预览、对象级撤销 | [dock.cpp](../../src/dock.cpp)、[editor_timeline.cpp](../../src/editor_timeline.cpp)、[editor_curves.cpp](../../src/editor_curves.cpp)、[timeline_object.cpp](../../src/timeline_object.cpp) |
| 状态与投影 | 舞台状态读写、导入深度、统一的相机、层、灯、FX 求值 | [model.cpp](../../src/model.cpp)、[import_depth.hpp](../../src/import_depth.hpp)、[scene_evaluator.cpp](../../src/scene_evaluator.cpp)、[core.cpp](../../src/core.cpp) |
| FX 与合成 | 固定效果 ID、参数定义、着色器及 GPU 调度 | [fx_catalog.cpp](../../src/fx_catalog.cpp)、[fx_model.cpp](../../src/fx_model.cpp)、[fx_renderer.cpp](../../src/fx_renderer.cpp)、[data](../../data) |
| 预设 | 生成可编辑关键帧、独立接收者蒙版、装饰构图及序列化 | [composer.cpp](../../src/presets/composer.cpp)、[stage_motion.inc](../../src/presets/stage_motion.inc)、[style_art.hpp](../../src/presets/style_art.hpp)、[presets.cpp](../../src/presets/presets.cpp) |
| 工程管理 | 来源树收集和重建、本地素材发现、目录或 ZIP 归档 | [project_obs.cpp](../../src/project/project_obs.cpp)、[project_document.cpp](../../src/project/project_document.cpp)、[project_archive.cpp](../../src/project/project_archive.cpp) |

`obs_spatial_fx_stage` 是已保存 OBS 场景中的来源类型 ID。需要直接加载既有 OBS 场景的替代插件应实现该来源的生命周期和状态读取。同一个 OBS 进程只应部署一个该 ID 的提供者。Dock ID 为 `obs-spatial-fx.dock`，使用 `OBS_FRONTEND_EVENT_FINISHED_LOADING` 后的 `obs_frontend_add_dock_by_id` 注册。使用 `obs_scene_enum_items` 枚举，属性按钮使用 `obs_properties_add_button2`。舞台还注册了三个进程内 OBS proc `spatial_fx_get_state`、`spatial_fx_set_state`、`spatial_fx_get_metrics`，签名和数据所有权以 `stage.cpp` 为准。跨进程转换工具使用工程文件作为交换入口。

## 2. 来源、舞台与实例标识

| 字段 | 作用 |
|---|---|
| `layers[].uuid` | OBS 来源 UUID。一个源可出现在多条场景项或多个 Spatial FX 实例上。 |
| `layers[].scene_uuid` 和 `item_id` | OBS 场景内的引用。联合来源 UUID 用于重建原项关联。 |
| `layers[].instance_id` | Spatial FX 层实例的稳定键。时间轴编辑、绑定、预设接收者和 FX 归属跟随该键。 |
| `light_instance_id` | 灯光实例 ID。附加灯位于 `extra_lights`，使用相同的灯光字段结构。 |
| `fx_stack.effects[].id` | FX 目录内的稳定效果 ID，和所属层 `instance_id` 共同确定 FX 时间轴对象。 |

导入时读取场景项现有尺寸、裁切、对齐、缩放与边界。`importPlane()` 补偿世界位置和缩放以保持导入画面的屏幕位置和大小。分批导入时已导入的场景项作为深度锚点，同一项的副本继承深度，相邻锚点之间插值。首次无锚点时按从底到顶序号分配 180 的深度间距。图层名称和 UI 行号可以随时改变。导入、删除、重排后按稳定键解析引用。

## 3. 坐标和逐帧求值

- 世界原点在画面中心，X 向右、Y 向下，默认相机下 Z 越大越远。默认相机位置 `(0, 0, -1500)`，垂直 FOV `40°`。旋转单位为度，作用顺序为 `Rz × Ry × Rx`。缩放 `1` 为原尺寸，透明度取 `0～1`。
- 将世界点减去相机位置，再施加相机旋转的逆变换，得到视图点 `(vx, vy, vz)`。基础投影函数在 `vz <= 10` 时返回无效。焦距 `f = H / (2 × tan(fov × π / 360))`，屏幕点为 `(W/2 + vx × f/vz, H/2 + vy × f/vz)`。完整图层行为还依赖 [坐标约定](../architecture/SPATIAL_COORDINATE_CONTRACT.md) 中的透视权重、导入尺寸、裁切与排序。
- 先保留基础布局与导入默认值，再由 `evaluateSceneAt()` 按当前时间求出实际图层位姿、灯光和 FX。播放与定位只改变求值时刻。灯光绑定将局部灯位经图层最终缩放、旋转与平移转换到世界空间一次。亮度、形状控制等灯光数值从当前帧轨道读出。
- 舞台绘制、几何蒙版和 FX 消费同一时间基准。预览或播放使用时间轴秒数，普通运行使用实际秒数。定位、倒退、循环和播放域切换要使上一帧历史失效。
- 时间轴初始显示 6 秒。播放尾点由有效时间内容决定，保持现有轨道与预设范围的计算规则。滑条的 XYZ 位置映射为 −2000～2000，角度 −360°～360°，连续参数步进为 0.01，超范围输入走数值框。滑条范围属于 UI，字段可接受范围查模型读取器与参数描述。

## 4. 舞台状态与时间轴文件结构

OBS 来源的 `private_settings.spatial_fx_model` 保存舞台状态。工程导出同时把该状态写入舞台来源的 `settings`，并把 `playing` 存为 `false`。当前写入版本是 `schema_version: 6`。下面是单条轨道的数据示例，可嵌入 `layers[]` 对象的 `animation` 数组。两帧分别为 `0` 秒与 `2.5` 秒。

```json
{
  "parameter": "x",
  "enabled": true,
  "locked": false,
  "shortest": false,
  "keys": [
    {"time_us": "0", "value": 20, "mode": 0},
    {"time_us": "2500000", "value": 100, "mode": 0}
  ]
}
```

| 项 | 写入和读取规则 |
|---|---|
| 时间 | `time_us`、`timeline_position_us` 及预设的 `*_us` 为十进制微秒字符串。解析时保留整数精度，秒只用于 UI、采样等计算。 |
| 轨道 | `animation[]` 以 `parameter` 字符串标识。相机轨在舞台根对象，合成轨在 `composite`，主灯轨在 `light_animation`，层与 FX 各自嵌入 `animation`。 |
| 插值编号 | `0 Linear`、`1 LegacySmooth`、`2 LegacyCubic`、`3 EaseIn`、`4 EaseOut`、`5 EaseBoth`、`6 Hold`、`7 Bezier`。同时保留 `shortest`、`in_x/y`、`out_x/y`、`in_absolute`、`out_absolute`、`legacy_from/to`，以支持角度和历史曲线。 |
| 轨道值 | 连续参数插值，模式保持，计数在插值后取整并约束范围。使用参数描述解析类型，避免将所有数值按同一种方式采样。 |
| FX | `fx_stack` 包含 `attached` 和 `effects[]`。效果对象按 `id` 定位，`parameters` 使用目录中的字符串键，颜色、强度、路径与 `animation` 分别保存。组的界面展开状态与计算开关的语义分开。 |
| 预设 | 已生成运动按普通关键帧求值。`presets_geometries` 保存装饰、形状与转场几何，`receivers[]` 按层实例 ID 关联。`presets_instances` 保存选择快照、种子与生成轨记录。已有结果用已保存的轨道和几何渲染。 |

读取、默认值、限额和兼容分支以 [model.cpp](../../src/model.cpp)、[animation_io.hpp](../../src/animation_io.hpp)、[animation.hpp](../../src/animation.hpp)、[fx_model.cpp](../../src/fx_model.cpp)、[presets.cpp](../../src/presets/presets.cpp) 为准。旧格式的有限预设运动块由 [motion_migration.cpp](../../src/motion_migration.cpp) 转换为普通轨道，转换失败时原子回退并保留原数据。转换器应保留它不会解释的原始字段，并在遇到超出支持范围的版本时报告失败，避免覆盖原工程。

## 5. JSON 与场景包导入

| 标识 | 实际含义 |
|---|---|
| `format: "obs-spatial-fx-project"` 和 `version: 1` | 工程导出容器的格式和版本。 |
| `schema_version: 6` | 舞台状态版本，位于舞台来源配置中。 |
| `plugin_version` | 导出元数据。v3.6.6-b 的写入代码仍填 `"3.6.0"`，以 `format`、`version` 和 `schema_version` 判定解析方式。 |

工程根对象含 `scene_name`、`root_uuid`、`sources[]` 和 `requirements[]`。`sources[]` 使用 OBS 保存来源对象的结构，每项至少含唯一 `uuid`、来源类型 `id` 与对象类型的 `settings`。`root_uuid` 对应的条目须为 `id: "scene"`。实现还保留嵌套场景、组、过滤器、相关来源和 OBS 私有设置。窗口捕捉、外部发送端、第三方 OBS 来源、设备及网络资源依赖目标机提供。

| 用户操作 | 兼容行为 |
|---|---|
| 导出工程 JSON | 保存来源与 Spatial FX 状态及素材引用，素材原件留在原位置。 |
| 导入工程 JSON | 按文件中的场景名称找同名 OBS 场景，存在则按流程覆盖该场景，否则创建；缺少本地文件时报告所需重链路径。 |
| 导出完整场景包 | ZIP 根目录保存 `project.json`，资产及其引用由清单描述，包含 `relative_path`、`size`、`sha256` 和 `pointers` 等字段。 |
| 导入完整场景包 | 选已解压目录，或选 ZIP 和解压位置。在插件中验证、重链并新建场景。来源和实例引用需要按导入映射更新，避免覆盖同名场景。 |

可移植包的来源配置路径通过清单指针定位。按 JSON Pointer 的 `~0`、`~1` 规则解释转义，重链到实际解压路径。读取前校验根清单、唯一标识、路径、大小与哈希。归档实现限制清单为 64 MiB，并防止相对路径逃逸、Windows 路径冲突及重解析点。验证完成再提交到目标场景。字段与路径规则详见 [project_document.cpp](../../src/project/project_document.cpp) 和 [project_archive.cpp](../../src/project/project_archive.cpp)。

## 6. 特效、遮罩与实时渲染

- OBS 模块在图形上下文中采集来源纹理和绘制。来源采集前恢复 OBS 默认混合状态，保留来源自身的 Alpha 约定。舞台最后按预乘 Alpha 合成，透明度、裁切和蒙版同步作用于 RGB 与 Alpha。验证应包含透明图、窗口捕捉与可用的外部发送端，在深色和浅色背景上检查边缘。
- 所有 `gs_*` 调用在图形上下文中执行。纹理和着色器缓存复用。渲染消费不可变快照，磁盘读写、音频分析和 UI 事务在渲染线程之外完成。处理来源失效、尺寸变化和场景切换时释放或重新分配对应缓存。
- 舞台灯光与 FX 独立控制。「受光与阴影」中的附加光源单独求值。舞台轮廓光从普通表面 FX 之后、局部阴影、辉光与星芒扩展之前的表面轮廓提取，并遵守有效裁切。局部内外阴影用独立偏移与模糊参数。重新实现这些效果时对照着色器与舞台渲染顺序，尤其要检查半透明边缘和扩展区域。
- v3.6.6-b 的随机预设分别指定参与运动的层与接收转场的层。装饰为程序几何，不依赖外部视频素材。生成时使用起始时刻的求值和同一相机投影避让画面主体。少量与丰富档有独立的构图规则。重抽可限于运动、转场或装饰之一。向时间轴追加时，从前一段结束状态衔接并保留区间外轨道数据。种子可复现实验，跨实现画面对照应以保存的轨道和几何作为输入。

## 7. 接手与验收顺序

1. **构建与部署。** 在 VS2022 x64 环境按 [构建说明](../../BUILDING.md) 固定 OBS SDK、Qt6、CMake 与 Ninja，执行 `tools\build.cmd 4`。将测试版本装入隔离的 OBS 33.0.1。正式系统插件目录为 `C:\ProgramData\obs-studio\plugins\obs-spatial-fx`。安装包携带插件和对应资源，OBS 与 Qt 运行库由宿主提供。确认原生 Dock、已有来源加载及重启后的来源 ID。
2. **验证数据往返。** 构造背景、透明角色、同源副本、标题和绑定灯光。给两个角色写不同关键帧，保存并重载。核对实例 ID、秒与微秒转换、Bézier、大时间戳、缺少可选字段和失效引用。再导出 JSON 与完整包，分别验证同名覆盖、新建、解压重链及缺少素材的错误反馈。
3. **验证画面。** 对同一工程固定时刻截取原插件和兼容版的 OBS 舞台图像。检查原始布局、近裁剪与深度、只作用于标题的转场、光源绑定、局部阴影与透明边缘。保存原始帧、像素差和涉及的工程版本。跨 GPU 比较时记录阈值与实际差异，逐项判定。
4. **验证实时行为。** 使用相同场景与帧率测量渲染耗时、丢帧和资源。分别测试关闭、单效果和组合效果。当前版五实例 1080p60 和三种旧工程回放的历史实测见 [测试报告](TEST_REPORT.md)。集成显卡、实际推流与功耗在该报告中为 NOT RUN。
5. **冻结交付载荷。** 用最终安装包重新加载宿主，记录 DLL、着色器与安装器 SHA-256，留存源码快照和隔离测试证据。项目根目录的 [LICENSE](../../LICENSE) 与源码内第三方许可证随对应代码一并核对。

可按实现范围运行项目中已有的测试。

```powershell
ctest --test-dir build -R 'spatial-(model|animation|scene-evaluator|timeline-object|editor-timeline)$' --output-on-failure
ctest --test-dir build -R 'spatial-(project-document|project-archive|presets|composer|preset-panel)$' --output-on-failure
ctest --test-dir build -R 'spatial-fx(-assets|-stage|-clock)?$' --output-on-failure
```

同一套工程建议留存输入 JSON 或场景包、软件与硬件版本、三张定时帧、关联测试日志和最终载荷哈希。插件层、存档层和画面层分开记录结果，使接手者能定位兼容差异。
