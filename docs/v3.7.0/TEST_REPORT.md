# OBS Spatial FX v3.7.0 专项测试报告

日期：2026-11-29。实际平台：Windows10 22H2 x64（19045）、AMD Ryzen7 5800X（8核16线程）、Radeon RX6900XT，驱动32.0.21045.20006；OBS33.0.1、Qt6.11.1、D3D11。分辨率1920×1080、60fps。

## 变更范围与执行

新坐标、装配、透明合成、世界阴影、预设运动与 schema7 工程读写属于公共管线，执行其调用方的关联测试。BPM、无关 FX 穷举、OBS32 与其他设备未执行。使用说明书随后按用户要求更新，浏览器验收独立记录在 `manual/VALIDATION.json`。

实际编译命令：`cmd /c "tools\build.cmd 5"`，日志 `work/v3.7.0/build-candidate.log`。产出真实 x64 插件与 GUI 安装器。

CTest 命令：`ctest --test-dir build -R "^(spatial-core|spatial-assembly|spatial-occlusion|spatial-shadow-cube|spatial-model|spatial-scene-evaluator|spatial-presets|spatial-composer|spatial-preset-panel|spatial-structure-panel|spatial-timeline-object|spatial-editor-timeline|spatial-project-document|spatial-project-archive|spatial-fx-stage)$" --output-on-failure`。15/15 PASS，日志 `tests-candidate.log`。

## 原生 OBS 检查

所有以下结果来自系统安装目录实际加载的候选载荷；`final-bridge/installed-path.json` 和 `restart-bridge/installed-path.json` 记录模块路径及 SHA256。

| 脚本证据目录 | PASS | FAIL | BLOCKED | NOT RUN |
|---|---:|---:|---:|---:|
| final-qa | 7 | 0 | 0 | 0 |
| final-persistence | 67 | 0 | 0 | 0 |
| final-ui | 32 | 0 | 0 | 3 |
| extra-gpu | 7 | 0 | 0 | 0 |
| restart | 4 | 0 | 0 | 0 |

覆盖多底板与同源插片、局部轨道、普通关键帧、预设/工程引用重映射、JSON/完整ZIP、旧工程拒绝、结构图预览/应用/取消/撤销、近裁剪、透明孔洞、交叉遮挡、单灯跨墙地硬影/软影、接收列表、FX投影隔离与保存重启。

原生 UI 脚本中未执行的物理标题栏点击、指针重叠点选及自定义清轨弹窗，分别由实际编译执行的 Qt 结构窗口测试覆盖；其原生交互状态保留 NOT RUN。

## 性能矩阵

命令：`python tests/v370_performance.py work/v3.7.0/final-bridge work/v3.7.0/performance --pid 21136 --gpu-script tests/v370_gpu_sample.ps1`；动态组增加 `--dynamic`，输出 `performance-dynamic`。

每组预热后采样至少60秒，静态组为背景、底板与多个透明人物插片；动态组为30个持续更新透明GIF插片加背景和底板。同一进程连续切换负载，缓存沿用。CPU、内存与GPU数值包含该 OBS 进程的其他工作。

| 负载（层数-阴影-灯数） | 秒 | OBS CPU % | 渲染 ms | GPU3D % | 专用显存 MiB | 渲染丢帧 | 状态 |
|---|---:|---:|---:|---:|---:|---:|---|
| 静态 / 6-off-0 | 61.8 | 0.42 | 0.526 | 0.00 | 500.6 | 0 | PASS |
| 静态 / 6-hard-1 | 61.6 | 0.38 | 0.518 | 0.00 | 521.1 | 0 | PASS |
| 静态 / 6-soft-1 | 61.0 | 0.41 | 0.563 | 0.00 | 521.1 | 0 | PASS |
| 静态 / 6-hard-4 | 62.3 | 0.43 | 0.584 | 0.00 | 576.9 | 0 | PASS |
| 静态 / 6-soft-4 | 61.8 | 0.41 | 0.555 | 0.00 | 576.9 | 0 | PASS |
| 静态 / 16-off-0 | 62.4 | 0.41 | 0.628 | 0.00 | 586.9 | 0 | PASS |
| 静态 / 16-hard-1 | 61.8 | 0.40 | 0.695 | 0.00 | 586.9 | 0 | PASS |
| 静态 / 16-soft-1 | 62.0 | 0.45 | 0.660 | 0.00 | 586.9 | 0 | PASS |
| 静态 / 16-hard-4 | 62.3 | 0.86 | 0.869 | 0.00 | 586.9 | 0 | PASS |
| 静态 / 16-soft-4 | 61.4 | 0.82 | 0.896 | 0.00 | 586.9 | 0 | PASS |
| 静态 / 32-off-0 | 62.2 | 0.82 | 0.842 | 0.00 | 602.9 | 0 | PASS |
| 静态 / 32-hard-1 | 62.3 | 0.86 | 0.964 | 0.00 | 602.9 | 0 | PASS |
| 静态 / 32-soft-1 | 62.6 | 0.94 | 1.029 | 0.00 | 602.9 | 0 | PASS |
| 静态 / 32-hard-4 | 62.8 | 0.88 | 1.304 | 0.00 | 604.9 | 0 | PASS |
| 静态 / 32-soft-4 | 61.0 | 0.95 | 1.329 | 0.00 | 607.0 | 0 | PASS |
| 动态透明 / 32-off-0 | 62.1 | 0.83 | 0.914 | 0.00 | 644.8 | 0 | PASS |
| 动态透明 / 32-hard-4 | 60.9 | 2.08 | 3.387 | 0.00 | 727.0 | 0 | PASS |
| 动态透明 / 32-soft-4 | 62.0 | 2.23 | 3.768 | 0.00 | 727.2 | 0 | PASS |

GPU3D 列为每次采样该进程最繁忙3D引擎的均值，显存为进程专用显存计数均值。逐秒数据、实际帧数、FPS、私有内存、共享显存及分配计数见两组 `performance.json`、`gpu-*.json`。缓存分配在预热后保持不变，未以每帧分配换取效果。

本轮未测电功率，不提供瓦数或节电比例。动态GIF用于验证动态透明处理路径，Spout/NDI实机发送端、互联网推流、其他硬件与数小时连续运行均为 NOT RUN。

## 安装、恢复与载荷

- PASS：运行中安装退出10，DLL哈希未变化；正常覆盖安装退出0；控制面板登记3.7.0。
- PASS：隔离 OBS33.0.1 从系统安装目录加载最终 DLL，插件和 shader 与构建一致。
- PASS：保存后正常退出、重启后的模型与输出一致；退出和环境还原记录在各桥接目录和 `cleanup.json`。
- PASS：安装器内嵌的23项资源逐字节核对；没有 OBS/Qt DLL 或 QA 驱动。

| 文件 | SHA256 |
|---|---|
| obs-spatial-fx.dll | `068E2FD850CAA424E2661B28D81D5778EB4552341DA09CFBB6788F9E617D4476` |
| spatial.effect | `52CF58FF7EFCFB22A3A49B83D9BF70946E931E5B3F583E70B537EC81958DB234` |
| 首次本地验收安装器 | `CC13AC1F0C9C3636A1B098A20969FF7F6C4609753EF9E6024E5490779E03903C` |
| 发布安装器 OBS_Spatial_FX_V3.7.0_Setup.exe | `5F993DBD6E921ADE10D8CA1283FAC5E56B285075D1A4EB73B09BD375CCAA980B` |

源码与证据ZIP另有逐文件清单和校验值，完整交付物见 `dist/v3.7.0/SHA256SUMS.txt`。

发布打包只更新内嵌 README，实际执行 `cmd /c "call msvc\setup_x64.bat >nul && third_party\cmake\cmake-4.4.5-windows-x86_64\bin\cmake.exe --build build --target spatial-setup --parallel 4"`，RC 与安装器重新链接，DLL 哈希不变。首次安装验收结果对应上表首次安装器；发布安装器单独核对23项内嵌资源，仅README资源变化，不重复无关运行测试。

## 开发过程中的失败记录

初始交叉排序、尺寸规则和旧格式校验均实际观察过 RED 后修正。第一轮 GPU 调试因新 shader 和旧 DLL 常量不同步导致空画面与缺参数日志，保留 `draft-qa/` 和 `draft-bridge/` 失败记录；最终检查使用独立目录。JSON测试首次以显示名称匹配多实例，实际导入成功但断言匹配失败，改按稳定身份映射后重跑通过。补充GPU测试首次错误保留了已移除底板的父引用，触发格式校验；修正为自由图层夹具后重跑通过，原失败证据保留在 `extra-gpu-first/`。

旧版本 GPU 基准对照为 NOT RUN；本报告只给出本版当前负载结果，不推算相对旧版的性能提升。
