# OBS Spatial FX v3.9.0 发布记录

2026-12-14 · [GitHub Release](https://github.com/tesilayang/obs-spatialFX/releases/tag/v3.9.0) · `main` · `v3.9.0` · [更新说明](RELEASE.md)

执行 `tools/finish.cmd`。首轮安装验收未检测到第一次 Delete 的取消确认框，未生成交付包。失败批次和还原记录已保留。未调整产品代码、检查项或验收阈值，随后两次完整验收通过。首轮原因未确认。

- [首次检查](../../../../testing/archive/v3.9.0/finish-20261214-163407-c8ec6ebc4f3641909072621b4ecb3404/TEST_REPORT.md)
- [第一次复验](../../../../testing/archive/v3.9.0/finish-20261214-163805-8ce6258344de46369055cf6fc5ca1c36/TEST_REPORT.md)
- [发布批次](../../../../testing/archive/v3.9.0/finish-20261214-164141-8c1dca5120b3433c9382396b41ba83ef/TEST_REPORT.md)

最终批次通过 37 项离线测试。共享 OBS 33.0.1 分别加载开发版及 ProgramData 下安装版，各通过 76 项，均检测到取消和确认操作。两次退出泄漏计数均为 0，测试驱动已移除，原始文件已还原。核验 24 项资源与 67 个安装文件。

- 安装器 SHA256 `a73eb4bddd0ca9d79c37c316862da396c02c64899434a61f6829b6fcf4c3384c`
- 插件 SHA256 `e417cf4b88b3e04bac39f3639d3d1b7b25e37846d1480e32ecfd79faddacb98e`
- 正式归档 `releases/archive/v3.9.0/release-verified/`。保留本地交付包中的六项内容，另附两本 HTML 说明书，并为八项文件生成发布校验表。
- 发布核对范围包括远端主分支、标签、README、Latest 状态、附件名、大小和 SHA256。读回记录归入本地 `archive/versions/v3.9.0/evidence/publication/`。
