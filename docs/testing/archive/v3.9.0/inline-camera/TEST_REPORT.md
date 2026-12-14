# Spatial FX v3.9.0 · 镜头与卡片实机验收

2026-12-14 · 本地安装通过 · `finish-20261214-133008-cef5e1249e1f40f6a118e69a9996b489`

图层、摄像机、空间装配可以分别展开和收起。片段轨用于编排切换时间，机位时间轴用于记录取景和运动。「增加机位」沿用所选机位的取景和关键帧。卡片设置在列表下展开，应用保存草稿，取消或收起会放弃草稿。预览会改变实际 OBS 输出，后台轮换照常计时。直播前请在测试场景调试。

## 验收结果

| 项目 | 状态 | 记录 |
| --- | --- | --- |
| 代码和文档 | PASS | `codex/v3.9.0`，HEAD `3be9d59`。已读开发、构建、空间装配、交接、清理及版本计划。保留原有未提交工作。 |
| 编译和离线测试 | PASS | `tools/finish.cmd` 调用 `tools/build.cmd`、`tools/test.cmd`。37 项通过，含 100%、125%、150% 缩放。修正悬停提示提前显示。 |
| 共享 OBS 实机 | PASS | 复用 `shared/runtime/obs33`。开发版和安装版分别 67/67，正常退出，两次退出泄漏计数均为 0。 |
| 交互和渲染 | PASS | 核对折叠标题无重叠、图层删除确认与撤销、机位草稿居中和移开、取消后的实际前景、手动切镜及 BPM 轮换。人工查看五张安装版 Dock 截图。 |
| 安装 | PASS | 本机 3.9.0 → 3.9.0，安装器退出码 0。核对 24 项资源和 67 个落盘文件，加载路径 `C:\ProgramData\obs-studio\plugins\obs-spatial-fx\portable33\obs-spatial-fx\obs-spatial-fx.dll`。 |
| 包和还原 | PASS | `dist/v3.9.0` 七个文件逐一读回 SHA256。共享插件、配置与程序已恢复并核验，测试驱动已清除。 |
| 归档和检查 | PASS | `develop` 原基线及接续基线后检、`package` 和 `cleanup` 审计、清理前后检查通过。临时日志和基线按路径及内容复核后迁至 `archive/versions/v3.9.0/evidence/inline-camera/`，移除本次空测试目录，active 已空。 |
| 对外操作 | NOT RUN | 未下载依赖、提交、推送、打标签或发布。未进行长时间直播测试。 |

## 证据

- 最终批次位于 `archive/versions/v3.9.0/evidence/finish-20261214-133008-cef5e1249e1f40f6a118e69a9996b489`。`qa` 与 `installed` 各含 `dock-smoke.json`、`module.json`、`restore.txt` 和现场截图。
- 首轮 `finish-20261214-132153-0157786adac74e17b05e7785ada0d2ab` 为 FAIL。删除确认、取消预览和 BPM 回切检查失败。已将确认响应绑定到每次按键，核对两次对话框和撤销后的前景。第二轮 `finish-20261214-132700-34d7fb97e6f3483fb76f3e364353075b` 功能通过，人工检查发现收起截图空白。调整布局时机并增加三标题同时可见检查后重跑完整批次。历史记录保留。
- 安装模块 SHA256 `d1a99acf9c1bb3df55dfc2a59cdcdd1302f40950c53b515aba326a80c6074c7d`
- 安装器 SHA256 `b7d12230af64c15f73785d8bf476919cbf22b4990fc5c22de63f64ace0e3adda`
