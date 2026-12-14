# v3.8.0 专项测试与本地交付报告

本报告对应首次本地交付，正式资产归档于 `releases/archive/v3.8.0/release-verified/`。2026-12-08后续UI修订的最终DLL与专项结果见 `docs/v3.8.0/UI_FIX_20261208.md` 和同版本发布归档，不能将本报告的初版哈希或性能结果直接视作修订载荷验收。

日期：2026-12-08。本轮本地候选供用户确认，未发布 GitHub，未更新使用说明书。

## 载荷与范围

最终 DLL SHA256：`8F303D993A7814B092B1E179BD34261834AF595D608E66E8B7C908AA2485A543`。安装包 SHA256：`D886DFA880B1320B5370788C572429EBE6D0935051B52009C3FA2E4589C52F24`。实际安装记录位于 `archive/versions/v3.8.0/evidence/install-final.json`；最终运行与重启分别见 `evidence/verified-bridge/installed-path.json`、`evidence/restart-bridge/installed-path.json`，均与最终 DLL 相同。

覆盖自动法线、空间聚光/光路、独立生成器、残像、局部FPS、多色渐变、转场、黑边、FX目录/实例/UI，以及直接受影响的动画和工程回读。未扩展为无关旧算法逐项全量回归、BPM分析或缺素材报警穷举。

## 执行命令

以下命令均已实际运行，Python 使用本机运行时：`C:/Users/admin/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe`。

下方命令保留当时的原始执行路径；对应输出已按版本归档到 `archive/versions/v3.8.0/evidence/`。这些历史命令用于追溯，不应直接覆盖归档证据。

```powershell
cmd /c "tools\build.cmd 5"
& third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe --test-dir build -R '^(spatial-v380-.+|spatial-model|spatial-fx|spatial-fx-stage|spatial-timeline-object|spatial-editor-timeline|spatial-scene-evaluator|spatial-fx-panel-scroll|spatial-project-document)$' --output-on-failure
powershell -NoProfile -File work/v3.8.0/implementation/install.ps1 -Label install-final
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/v3.8.0/verified-bridge
python tests/v380_acceptance.py work/v3.8.0/verified-bridge work/v3.8.0/verified-native
python tests/v380_extra.py work/v3.8.0/verified-bridge work/v3.8.0/verified-extra-final
python tests/v380_echo_stage.py work/v3.8.0/verified-bridge work/v3.8.0/verified-echo-stage
python tests/v380_ui_acceptance.py work/v3.8.0/verified-bridge work/v3.8.0/verified-extra work/v3.8.0/verified-ui
python tests/v380_performance.py work/v3.8.0/verified-bridge work/v3.8.0/verified-performance
python tests/v380_restart.py work/v3.8.0/verified-bridge work/v3.8.0/verified-extra-final work/v3.8.0/restart-expected --save
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/v3.8.0/restart-bridge
python tests/v380_restart.py work/v3.8.0/restart-bridge work/v3.8.0/restart-expected work/v3.8.0/restart
python work/v3.8.0/restore_runtime.py
python tools/package_v380.py
```

阶段实际编译日志 `implementation/integration-build-1.log` 至 `integration-build-7.log`；最终专项 CTest `implementation/tests-final.log` 为 **16 PASS / 0 FAIL**。

## 实际运行结果

| 证据目录（均在 archive/versions/v3.8.0/evidence） | 结果 | 验证内容 |
|---|---|---|
| verified-native | 35 PASS | OBS33.0.1、自动法线、镜像、椭圆光斑、光路、渐变/描边、遮罩边界、黑边、十生成器及局部FPS |
| verified-extra-final | 16 PASS | 独立FX实例；色标/生成器/聚光/黑边关键帧；插片锚点；JSON与ZIP恢复新参数、绑定与动画 |
| verified-echo-stage | 3 PASS | 真实来源由不透明蓝切换为半透明红，旧像比主体近/远两种世界深度关系 |
| verified-ui | 6 PASS、1 BLOCKED | 原生Qt颜色实时预览、取消、接受与撤销；不产生桌面原生tooltip；失焦收回气泡 |
| restart | 4 PASS | 完整schema8字段、保存画面、OBS场景合成与无GPU管线失败 |

独立组件另有：多色/时间处理/共享遮罩真实 GPU 73 PASS；半透明残像合成 D3D 35 PASS；最新舞台shader和材质 D3D 11 PASS；生成器界面路由 43 PASS。组件不能替代上表实际 OBS 验证；54族声明路由表见 FX_UI_COVERAGE.json。

关键实图：`evidence/verified-native/03-auto-normal.png`、`06-elliptical-spot.png`、`08-visible-light-path.png`、`11-four-color-overlay.png`、`19-generator-sakura.png`、`23-colored-historical-echoes.png`；原生界面截图在 `evidence/verified-bridge/`，颜色预览与取消在 `evidence/verified-ui/`。

## 1080p/60fps 性能

Windows10 22H2（19045），Ryzen7 5800X 8核16线程，约32GiB系统内存，RX6900XT，驱动32.0.21045.29003；OBS33.0.1。每组预热10秒后采样至少60秒，动画持续播放。采样读取OBS GetStats，不运行GPU性能计数器，不进行录制或推流编码。

基础为墙、底板、插片3图层；材质组开启3图层自动法线、空间聚光、阴影和光路；粒子组为512花瓣、前后共享数量；残像组为单对象3/8层，以及4对象各8层、全舞台32层。

| 场景 | 秒 | OBS平均渲染ms | 平均CPU% | 平均fps | 新增渲染跳帧 | 预热后分配计数 | 结果 |
|---|---:|---:|---:|---:|---:|---|---|
| baseline | 60.06 | 0.327 | 0.333 | 60.00 | 0 | 0→0 | PASS |
| normal-spot-beam | 60.06 | 0.850 | 0.704 | 60.00 | 0 | 7→7 | PASS |
| particles512 | 60.05 | 0.375 | 0.309 | 60.00 | 0 | 11→11 | PASS |
| echo3 | 60.05 | 0.332 | 0.332 | 60.00 | 0 | 15→15 | PASS |
| echo8 | 60.05 | 0.373 | 0.288 | 60.00 | 0 | 20→20 | PASS |
| echo32 | 60.05 | 0.645 | 0.494 | 60.00 | 0 | 47→47 | PASS |

逐秒样本、OBS进程内存、舞台提交均值与截图见 `evidence/verified-performance/`。OBS平均渲染时间为OBS统计，舞台提交均值为CPU提交统计；均不冒充单帧GPU p95。绝对OBS内存含本轮测试夹具和UI，不当作插件独占内存。以上是本开发设备结果；功耗、集显、其他显卡和实际推流编码压力未验证。

## 三维粒子研究与未执行项

真实三维独立原型：2560个D3D时间戳样本，五类粒子、128/512、普通/高覆盖及交替顺序。GPU平均新增最大0.236ms，配对增量p95最大0.904ms，CPU平均新增最大0.128ms；缓存图形资源稳定。没有发现可提前否决三维的性能证据。研究明细见[三维粒子研究](../../../../research/archive/v3.8.0/particles/PARTICLE_3D_RESEARCH.md)。

当前交付为分层2.5D；完整三维模式未接入生产UI。原型中仍有临时CPU分配，接入前须池化。完整120秒×3轮、光路组合、集显和生产集成门槛未完成，因此没有把短样本标为三维正式验收。研究明细见 PARTICLE_3D_RESEARCH.md，原型源码、命令、CSV与图像随Evidence.zip交付。

| 项目 | 状态 | 记录 |
|---|---|---|
| 三维原型短样本 | PASS | 粒子不进入BSP，深度排序与三层表面ray/Alpha遮挡 |
| 三维120秒×3轮、光路组合、完整生产集成 | NOT RUN | UI入口隐藏 |
| 集显与其他GPU/系统 | BLOCKED | 当前设备无可用集显/其他GPU |
| 一秒气泡出现的自动化复验 | BLOCKED | 窗口已激活但事件环境中计时未触发；无桌面原生tooltip和失焦隐藏检查PASS |
| 功耗、GPU系统计数器、连续数小时、实际推流编码 | NOT RUN | 不给出节能比例或整机推流保证 |
| 无关旧FX逐项/BPM/缺素材报警全量回归 | NOT RUN | 按项目标准只运行本版及直接关联测试 |

## 保留的失败与修复依据

- `evidence/initial-native/checks.json`：自动法线真实画面差值0，FAIL；法线纹理在多遍后被清除，改为逐受光pass重绑，最终差值约3.86并PASS。
- `evidence/final-extra/`：真实工程重建丢失FX，FAIL；算法编号和实例编号混淆，修复后`verified-extra-final` JSON/ZIP均PASS。
- `evidence/verified-extra/`：FX已恢复但测试错误要求动画通道原数组顺序，FAIL；通道按parameter语义比较，未放宽数值、模式、时间或关键帧内容，最终PASS。
- `evidence/implementation/integration-tests-4.log`、`integration-tests-5.log`：旧95/13组/schema5断言失败；改为新目录/schema8，最终16项PASS。
- 独立shader隔离、残像Alpha数学和零面积主体的RED日志保留在Evidence.zip。历史v3.7.1的AMD退出异常没有据此宣称已修复。

## 退出、环境与交付

最终实际载荷运行、重启均正常退出（exit0）；`cleanup.json`确认原配置逐字节恢复、QA驱动移除。安装器已实际静默安装并核对最终DLL；安装逻辑未改，仅增加版本/资源，本轮未扩大卸载及失败回滚全量测试。

交付包含安装包、对应源码ZIP、Evidence.zip、开发记录、版本变更、SHA256与PAYLOAD_MANIFEST。源码ZIP为当前工作树快照，基线d0d59b3；未创建GitHub Release，未把旧标签声明为本版源码。包内逐文件清单及CRC/SHA256由package_v380.py校验。
