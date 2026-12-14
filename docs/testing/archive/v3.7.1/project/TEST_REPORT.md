# OBS Spatial FX v3.7.1 专项测试报告

日期：2026-12-07。范围：摄像机位置朝向、三轴选择、作者偏移、插片锚点、依赖装配及其光影/保存调用方。

## 修改文件

- 新增求解器：`src/camera_facing.hpp`、`src/camera_facing.cpp`。
- 接入求值与保存：`src/spatial_assembly.hpp/.cpp`、`src/scene_evaluator.cpp`、`src/model.cpp`。
- 控件与历史：`src/editor.hpp/.cpp`、`src/timeline_object.cpp`。
- 版本与构建：`CMakeLists.txt`、`src/dock.cpp`、`src/plugin.cpp`、`installer/setup.cpp`、`installer/setup.rc.in`。
- 测试：`tests/camera_facing_tests.cpp`、`tests/camera_facing_evaluator.inc`、`tests/scene_evaluator_tests.cpp`、`tests/editor_timeline_tests.cpp`、`tests/v371_acceptance.py`、`tests/v371_extra.py`、`tests/v371_performance.py`。
- 交付与记录：`tools/package_v371.py`、`docs/architecture/SPATIAL_COORDINATE_CONTRACT.md`、`docs/v3.7.1/IMPLEMENTATION.md`、`RELEASE_NOTES.md`、本报告。

## 实际环境

Windows 10 22H2 x64（19045），AMD Ryzen 7 5800X，Radeon RX6900XT，驱动32.0.21045.29003；OBS33.0.1 / D3D11；1920×1080，60fps。硬件原始查询在证据包 `hardware.json`。

## 实际命令

```text
cmd /c "tools\build.cmd 5"
ctest --test-dir build -R "^(spatial-camera-facing|spatial-scene-evaluator|spatial-model|spatial-assembly|spatial-editor-timeline|spatial-timeline-object|spatial-structure-panel|spatial-composer|spatial-presets|spatial-project-document)$" --output-on-failure
powershell -NoProfile -File work/v3.7.1/install.ps1
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/v3.7.1/final-bridge
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/v3.7.1/restart-bridge
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/v3.7.1/shutdown-recheck-bridge
python tests/v371_acceptance.py work/v3.7.1/final-bridge work/v3.7.1/final-native
python tests/v371_extra.py work/v3.7.1/final-bridge work/v3.7.1/final-native work/v3.7.1/final-extra
python tests/v371_performance.py work/v3.7.1/final-bridge work/v3.7.1/final-performance --pid 21100
python tests/v371_performance.py work/v3.7.1/final-bridge work/v3.7.1/final-performance16 --pid 21100 --layers 16 --pressure-only
python tests/v371_performance.py work/v3.7.1/final-bridge work/v3.7.1/counter-isolation16 --pid 21100 --layers 16 --pressure-only --no-gpu-counters
python tests/v371_performance.py work/v3.7.1/final-bridge work/v3.7.1/counter-isolation32 --pid 21100 --layers 32 --pressure-only --no-gpu-counters
python tests/v371_performance.py work/v3.7.1/shutdown-recheck-bridge work/v3.7.1/shutdown-pressure32 --pid 13688 --layers 32 --pressure-only --no-gpu-counters
python tests/v370_restart.py work/v3.7.1/restart-bridge work/v3.7.1/final-native work/v3.7.1/restart
python work/v3.7.1/restore_runtime.py
python tools/package_v371.py
```

## 结果

- PASS：真实编译x64插件与安装器，日志 `build-final.log`。
- PASS：10项关联CTest，日志 `tests-final.log`；含自由中心、旋转参考框架、镜像缩放、裁切锚点、八种轴组合、后方镜头、退化回退、解除关系/父级删除与所有轴关闭、光源绑定及Qt界面历史。
- PASS：`final-native` 30项；失败0项。
- PASS：`final-extra` 14项；失败0项。
- PASS：`restart` 4项；失败0项。

原生检查覆盖平移转向、俯仰/偏航/翻滚独立开关、人工偏移、脚底接触、多底板、软影、锁定、撤销重做、复制、随机定位一致性、JSON/ZIP新字段以及保存重启。三次进程均从系统安装目录加载最终DLL，模块哈希独立记录。功能结果与退出结果分别统计。

## 性能与采样差异

各组预热后采样至少60秒，镜头在−450～450世界X之间循环；30或14张插片跟随，另有背景和底板。图像对照验证镜头确实移动。CPU/内存为整个OBS进程。GPU采样列PASS表示Windows GPU计数器采集成功，NOT RUN表示该轮主动关闭GPU计数器采样；最后状态独立判断OBS丢帧及资源复用。

| 组合 | 秒 | OBS CPU % | 平均渲染ms | 平均fps | 渲染丢帧 | GPU采样 | 状态 | 证据目录 |
|---|---:|---:|---:|---:|---:|---|---|---|
| 32层 / 朝向关 / 0灯 | 61.4 | 0.81 | 0.877 | 60.000 | 0 | PASS | PASS | `final-performance` |
| 32层 / 朝向开 / 0灯 | 61.9 | 0.93 | 1.314 | 60.000 | 0 | PASS | PASS | `final-performance` |
| 32层 / 朝向开 / 4灯 | 62.5 | 2.55 | 4.428 | 59.483 | 32 | PASS | FAIL | `final-performance` |
| 16层 / 朝向开 / 4灯 | 62.3 | 1.61 | 2.670 | 59.157 | 53 | PASS | FAIL | `final-performance16` |
| 16层 / 朝向开 / 4灯 | 60.1 | 1.53 | 2.398 | 60.000 | 0 | NOT RUN | PASS | `counter-isolation16` |
| 32层 / 朝向开 / 4灯 | 60.1 | 2.43 | 3.874 | 60.000 | 0 | NOT RUN | PASS | `counter-isolation32` |
| 32层 / 朝向开 / 4灯 | 60.1 | 2.40 | 3.978 | 60.000 | 0 | NOT RUN | PASS | `shutdown-pressure32` |

**开启Windows GPU计数器采样时，两组四灯压力测试为FAIL：32层约62秒丢32帧，16层约62秒丢53帧。** 随后保持相同场景、同一DLL，关闭GPU计数器采样，16层和32层各连续60秒均为0丢帧、约60fps，资源分配均稳定。两个复测的GPU数据标为NOT RUN。

结果表明丢帧与此轮外部GPU计数器采样同时出现，尚不能据此证明全部原因来自采样或驱动，也不能保证任意负载长期无丢帧。失败记录和后续复测分别保留，不相互替代。

同一最终DLL的基线与朝向无灯光组对照，平均渲染增加约0.437ms；对应缓存分配均为0，无新增图形处理通道。四灯组分配数预热后保持4，无逐帧资源创建。整机瓦数未测，不给出节电比例。

第一候选压力组另有9帧丢帧，保留 `draft-performance/performance.json`；最终压力失败在 `final-performance/`、`final-performance16/`，关闭GPU采样的复测在 `counter-isolation16/`、`counter-isolation32/`。首次朝向、解除关系以及审查边界用例均有真实RED日志，修正后最终专项测试通过。

## 退出异常与复核

- FAIL：最终长会话测试结束后，通过正常退出入口关闭OBS时，进程21100退出码−1。堆栈为 `amdxx64.dll → d3d11.dll → libobs-d3d11.dll!device_destroy → obs_shutdown`；Spatial FX已记录卸载。原始堆栈保留在 `final-bridge/driver-shutdown-crash.txt`。驱动内部地址不足以证明完整根因，当前不宣称该异常已修复。
- PASS：进程21132重启后恢复保存数据及逐像素输出一致，随后退出码0，内存泄漏0。
- PASS：新进程13688再运行32层四灯60秒压力组，关闭外部GPU计数器采样，结果及退出码分别见 `shutdown-pressure32/` 和 `shutdown-recheck-bridge/exit-status.json`。

本机本轮出现一次退出异常，后续两次退出复核正常。不得将三次全部标为PASS；后续需继续观察此驱动下的长会话退出稳定性。

## 真实截图与载荷

新增控件：`final-bridge/final-parameter-panel.png`；实际朝向画面与软阴影：`final-native/facing-on.png`、`final-native/facing-soft-shadow.png`；随机定位与工程往返：`final-extra/`。截图来自真实OBS，不是生成示意。

| 文件 | SHA256 |
|---|---|
| obs-spatial-fx.dll | `80949AA8B05D83CDC0384A41A93202C3B44F5B5D75DBE2EEA5714EE276E5CC6C` |
| spatial.effect | `52CF58FF7EFCFB22A3A49B83D9BF70946E931E5B3F583E70B537EC81958DB234` |
| OBS_Spatial_FX_V3.7.1_Setup.exe | `F050CE00F89FCD5CD6308A2DC6B0DF910D1DC8D9B57E8BCAACC2D3F4C9494D0C` |

安装器23项内嵌资源须逐字节核对，禁止包含Qt/OBS DLL与QA驱动。隔离配置恢复、QA移除和正常退出见证据包 `cleanup.json`、各桥接 `exit-status.json`。源码包附逐文件SHA256，交付目录提供 `SHA256SUMS.txt`。

## 未执行范围

- NOT RUN：无关FX穷举、BPM分析、缺素材报警等全量回归、OBS32、Windows11、其他硬件、真实推流和数小时长测。
- NOT RUN：说明书更新与GitHub发布，本轮用户未要求。

本版保留schema7；v3.7.0工程缺少新属性时默认关闭。更早格式继续拒绝。正式安装保留v3.7.1，旧交付物不改动。
