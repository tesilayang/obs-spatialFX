# Spatial FX v3.9.0 · 摄像机时间轴精简验收

2026-12-14　`finish-20261214-134738-81313185f98d4257bc8c45bd12e9eb5c`

标题右侧切换模式，时间轴循环直接显示主摄像机关键帧。管理机位请切到机位卡片，需要编辑旧片段时用「更多 → 显示镜头片段编排」。两处摄像机编辑器都将撤销和重做放在播放控制与时间输入之间。图层编辑器保持原布局。

| 核验项 | 状态 | 记录 |
| --- | --- | --- |
| 接手与改动 | PASS | `codex/v3.9.0`，HEAD `3be9d59`。已核对开发、构建、清理、空间契约与版本计划。保留已有改动。 |
| 构建和测试 | PASS | `tools/build.cmd`、`tools/test.cmd` 与 `tools/finish.cmd`。最终离线 37/37，通过三种缩放下的编辑器测试。 |
| 共享 OBS | PASS | 仅复用 `shared/runtime/obs33`。开发版 76/76，安装版 76/76，两次正常退出，泄漏计数 0。已核对两种模式的按钮位置、撤销与重做数值、模式切换、卡片预览、原片段数据和安装版截图。 |
| 本地交付 | PASS | 3.9.0 → 3.9.0 安装器退出码 0。安装版实际加载 `C:\ProgramData\obs-studio\plugins\obs-spatial-fx\portable33\obs-spatial-fx\obs-spatial-fx.dll`，SHA256 `e417cf4b88b3e04bac39f3639d3d1b7b25e37846d1480e32ecfd79faddacb98e`。dist 七项逐一读回，两个 ZIP 完整性检查通过。 |
| 恢复和清理 | PASS | 共享配置与插件还原，驱动已清除。基线及日志迁入 `archive/versions/v3.9.0/evidence/camera-compact`，迁移前后指纹一致。空测试目录已移除。开发及清理后检、打包和清理审计通过。 |
| 对外操作 | NOT RUN | 未外部下载、提交、推送、打标签或发布。 |

首轮 `finish-20261214-134611-2ff7b101b599436aa6be24f9b6fb1734` 的标题对齐检查为 FAIL。经截图定位，修正标题与模式框顶部对齐后重跑完整验收。原始证据保留于各自批次。最终证据在 `archive/versions/v3.9.0/evidence/finish-20261214-134738-81313185f98d4257bc8c45bd12e9eb5c`，包括 `qa` 与 `installed` 的模块、退出、恢复和逐项结果。
