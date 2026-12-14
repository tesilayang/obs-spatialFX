# v3.6.3 功能演示 HTML 交付记录

日期：2026-11-14。范围：推广展示演示稿。

## 内容

- 37 页、1920×1080、16:9 浅色卡片式演示。
- 覆盖镜头与动画、灯光、13 组 FX、预设、工程管理；目录依据当前 v3.6.3 源码与功能清单。
- 45 张本次实际 OBS 输出帧；另使用本次原生面板截图和留存的 v3.6.3 风格、装饰验证截图。嵌入资源共 67 张，包含同区域裁切放大图。
- 支持键盘和按钮翻页、目录、全屏、自动播放、截图放大、辉光与宽银幕拖动对比、8 种预设风格卡切换。
- 页面有淡入、平移动画；时间轴、曲线、节拍、呼吸和追加关系使用明确标注的 HTML 示意动画。
- HTML 自包含；系统字体，无网络字体、CDN 或服务端依赖。
- 第 36 页新增三种本机工作流的 CPU、内存、GPU 引擎与 GPU 功率实测，末页顺延至第 37 页。比较条件、各轮数据与限制见 `PERFORMANCE_REPORT.md`。

## 修改文件

本目录下 `build_showcase.py`、`showcase.css`、`showcase.js`、`verify_showcase.cjs`、生成的 HTML、图片资源、素材来源记录、分镜清单、构建清单与维护说明。性能补充另增加 `performance-results.json`、`performance-rounds.csv` 和 `PERFORMANCE_REPORT.md`；未修改插件、安装器和说明书。

## 实际命令

工作目录：`E:\obs spartialFX develop`。

```powershell
& tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/showcase-v363/bridge
& 'C:/Users/admin/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe' work/showcase-v363/capture.py
& tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/showcase-v363/bridge-extra
& 'C:/Users/admin/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe' work/showcase-v363/capture_extra.py
& 'C:/Users/admin/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe' docs/v3.6.3/showcase/build_showcase.py
$env:NODE_PATH='C:/Users/admin/.cache/codex-runtimes/codex-primary-runtime/dependencies/node/node_modules'
& 'F:/Program Files (x86)/Node/node.exe' docs/v3.6.3/showcase/verify_showcase.cjs
```

## 验证范围

| 检查 | 状态 | 证据 |
|---|---|---|
| 本次真实输出拍摄、最终安装 DLL 来源 | PASS | `work/showcase-v363/capture-manifest.json`、`capture-extra-manifest.json`、两组 `installed-path.json` |
| GPU 错误计数与着色器日志 | PASS | `capture-runtime.json`、`capture-extra-manifest.json`、两组 `obs-runtime.log` |
| 37 页逐页排版与截图 | PASS | `work/showcase-v363/browser/slide-01.png` 至 `slide-37.png`、`layout.json` |
| 浏览器专项检查 | PASS | `work/showcase-v363/browser/verification.json`，16 项，包括实测数值一致性 |
| 截图解码、来源文件 SHA256、离线无网络请求 | PASS | 浏览器验证记录、`SOURCES.json` |
| 原生进程正常退出与配置恢复 | PASS | 两组 `exit-status.json`、`environment-restored.json`；153 个原配置文件逐一匹配 |
| 三种工作流正式编码与资源、GPU 功率采样 | PASS | `work/showcase-v363/performance/product-*-report.json`，各 3 轮，采样期间均无渲染或编码丢帧 |
| 性能测试进程正常退出与配置恢复 | PASS | 性能工作目录四份 `*-exit.json` 与 `environment-restored.json`；153 个文件集合和 SHA256 相同，QA 与临时 Spout 已移出 |
| CPU、整机与板卡总功率测量 | BLOCKED | 无对应可用传感器或外接电表 |
| 插件 C++ 重新编译 | NOT RUN | 本次仅制作独立演示文档 |
| 插件无关功能全量回归、网络推流与长期稳定性 | NOT RUN | 本次范围为演示稿、截图采集与局部性能对照 |

初次抓图时隔离环境未启用测试 WebSocket，连接失败记录保存在 `capture-websocket-disabled.log`。初轮排版溢出和验证脚本选择到模板缩略图的问题已修正；初轮失败日志保存在 `work/showcase-v363/browser/verification-*.json` 与对应日志。最终结果单独记录，不覆盖失败状态。

截图拍摄使用已安装 v3.6.3，插件 DLL SHA256：`374b284c6509d1e36a7a2fb21abf9da86d2cb3c5567b42d21351edb72e924b5e`。实际页面生成物哈希见 `BUILD_MANIFEST.json`；分享文件校验见交付目录 `SHA256SUMS.txt`。

性能补充执行命令与 MSVC 功率助手编译记录见 `PERFORMANCE_REPORT.md`。旧版 36 页分享文件保留在 `work/showcase-v363/performance/presentation-before/`，原浏览器验证保留在 `browser-before-performance/`。不完整或探索性性能数据的排除规则位于性能工作目录 `EXCLUSIONS.md`。本次未提交 Git、推送或更新 Release。
