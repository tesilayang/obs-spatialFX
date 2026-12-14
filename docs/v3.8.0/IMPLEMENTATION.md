# v3.8.0 实施记录

## 发布整理 · 2026-12-08

本版发布材料包含初版实现和后续 FX 卡片、光效、残像、窄屏参数、粒子归属与漂移光效修订。最新能力与修复见 [发布说明](RELEASE_NOTES.md)，发布文件与核对记录见 [发布记录](PUBLICATION.md)。

以下为各开发阶段的实施记录。

确认日期：2026-12-08。基线：v3.7.1 `d0d59b3`。工作分支：`codex/v3.8.0`。

已确认执行 `UPGRADE_PLAN.md` 第二稿及10类/54入口目录。只交付本地安装包供用户确认，不发布GitHub、不更新说明书。

2026-12-08 UI修订：按用户最新反馈取消强制54功能族导航，保留10类分类，各保留处理器恢复独立名称、复选框及内联参数；处理器/实例数据结构继续沿用。灯光3个添加按钮同排、删除独占下一行。专项记录见 `UI_FIX_20261208.md`，正式交付物集中保存在 `releases/archive/v3.8.0/`。

- 基线：10项关联CTest PASS，实际命令和输出在 `archive/versions/v3.8.0/evidence/implementation/baseline.log`。
- 原源码备份：`archive/versions/v3.8.0/evidence/implementation/before-source.zip`；既有未提交文档保持原样。
- 已实现A：10类、54功能族、98处理器；显示分组与shader编号分离；同效果独立实例、模式参数/动画缓存；schema8；删除旧雨窗和局部聚光。
- 已实现B/C：自动材质、带符号TBN、椭圆聚光、目标跟随、独立光路及时间轴。
- 已实现D：雨、雪、樱花、彩带、浮尘、余烬、烟花、独立火焰、云和海面；目标前/后/两侧；三维原型另列实测状态。
- 已实现F：2～8稳定ID色标，线性光预乘插值；颜色实时预览与取消、数值动画。
- 已实现E/G：真实历史像素与世界姿态的彩色残像、局部FPS、22种共用内核手动遮罩、手动切入/缩放及舞台21:9黑边。最终安装载荷验证与打包结果见TEST_REPORT.md。

Ruling：在当前用户指定工作区使用独立开发分支并备份基线，复用已配置的VS/SDK构建环境；不移动既有用户文档。

Ruling：渲染文件由灯光模块先集中修改，粒子与残像提供独立API后顺序接入，避免并行覆盖公共合成代码。

## 文件与资源边界

| 范围 | 主要文件 | 资源策略 |
|---|---|---|
| FX目录与页面 | `fx_catalog.*`、`fx_families.inc`、`fx_model.cpp`、`fx_panel.*` | 默认关闭；抗锯齿互斥；FPS单实例；数字参数进入统一编辑器 |
| 自动HD-2D材质 | `material_normal*`、`dock_v380_lighting.inc`、`spatial.effect` | 原始Alpha/线性亮度；最长轴256，两张RGBA16F、四遍预处理；静态素材未变化直接复用 |
| 空间聚光灯 | `spotlight.*`、`light_beam.*`、`model.*`、`timeline_object.cpp` | 最多4灯；光路为透明锥体切片近似，独立开关 |
| 独立生成器 | `procedural_source.*`、`particle_renderer.*`、`generators_panel.*` | 最多16个，每个512粒子，前后共享数量，最多两张最长轴1024的纹理 |
| 多重残像 | `temporal_echo.*`、`echo_composite.*`、`stage.cpp` | 默认3层/对象，上限8层，全舞台32层，128MiB历史预算，默认半尺寸RGBA16F |
| 残像遮挡 | `echo_composite.*`、`presets/graphics.*` | 主体实际着色RGBA；R16F透过率atlas最多32格，格最长轴256，每帧最多一次atlas pass；细小遮挡边缘为该分辨率近似 |
| 局部降帧 | `fx_renderer.*`、`stage.cpp` | 1～60fps保持来源纹理，原始Alpha、法线和阴影共享同一保持帧；可量化图层运动 |
| 渐变与转场 | `gradient*`、`reveal_kernel.hpp`、`fx06.body`、`fx12.body`、`fx15.body`、`fx_geometry.inc` | 256×1浮点色带缓存；预设与手动遮罩共用内核；黑边最终合成一次 |
| 数据保存 | `model.cpp`、`project/project_document.cpp`、`DEVELOPMENT_STANDARDS.md` | schema7保留世界坐标和动画，只迁移结构并报告删除/近似映射项；schema6及更早拒绝 |

shader文本在模块载入时预读。图形资源在合法图形上下文中创建、复用和释放；渲染线程不执行磁盘读取或CPU readback。

## 联调修复

1. 初次真实OBS自动法线输出差值为0，记录FAIL。定位为OBS每遍结束会清除纹理绑定；在各受光绘制前重绑法线，真实输出复验差值约3.86。
2. 多色叠加第一次各模式输出相同；为FX12增加shader分支隔离，避免共用函数片段干扰被选择的处理器。
3. 旧FX测试硬编码95项、13组并使用schema5；按新目录和schema8更新关联断言，保留旧失败日志。
4. 残像直接乘主体Alpha会双重衰减半透明边。改为预乘颜色合成公式和中间遮挡透过率；normal/add一次绘制，screen额外反向减法一次。主体缩放归零时主体颜色清零，历史世界面继续存在。
5. 每个几何FX实例分别求值；预设与手动遮罩引用同一内核，避免首实例覆盖后续实例。
6. 工程重建会给实例分配新ID；首轮发现算法ID与默认实例ID相同，通用替换把算法ID也改写，导致效果丢失。`project/project_obs.cpp`对处理器ID保留原值，仅重映射实例及引用；JSON与ZIP均重新通过实际OBS回读。

实际编译：`cmd /c "tools\build.cmd 5"`。阶段构建及专项CTest归档在`archive/versions/v3.8.0/evidence/implementation/`。最终验证以[专项测试报告](../testing/archive/v3.8.0/plugin-acceptance/TEST_REPORT.md)和正式交付清单为准。

新增法线、聚光、粒子、渐变、残像及遮罩公式为本项目实现，没有复制Shoost等闭源代码。依赖和已有算法授权见`LICENSE`、`data/PROJECT_NOTICES.txt`、`data/effects/AA_NOTICES.txt`，技术核对来源见[FX 调研报告](../research/archive/v3.8.0/fx-catalog/RESEARCH.md)。

测试限定本版功能和实际受影响的公共调用方。失败日志保留；原有未提交历史文档、说明书、用户素材保持原样。最终报告绑定实际安装载荷哈希。
