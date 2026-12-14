# v3.8.1 定向验收 · 2026-12-12

原始证据：`archive/versions/v3.8.1/evidence/timeline/`。环境：Windows x64、MSVC、Qt6、隔离 OBS 33.0.1。

| 检查 | 结果 | 证据 |
| --- | --- | --- |
| 工具链、模板版本 | PASS | deps.log |
| 编译与安装 | PASS | build-first.log、build-final.log、install-final.log |
| 动画、轨道对象、编辑器、FX 面板 | PASS | tests-final.log，4/4 |
| 首轮 OBS | FAIL | obs/dock-smoke.json，首次点击未展开摄像机，垂直滚动未生效 |
| 修复重复折叠登记后重新安装、复测 | PASS | final/dock-smoke.json，18/18；final/obs-runtime.log、final/installed-path.json |
| QA 驱动移除、隔离配置恢复 | PASS | cleanup-final.json |

```powershell
& "$env:USERPROFILE\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe" tools/bootstrap.py --verify-only
.\tools\build.cmd
& shared/toolchain/third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe --test-dir build -V -R '^spatial-(editor-timeline|animation|timeline-object|fx-panel-scroll)$'
.\build\OBS_Spatial_FX_V3.8.1_Setup.exe /SILENT "/OBSROOT=$PWD\shared\runtime\obs33" /PORTABLE "/LOG=$PWD\work\v3.8.1\active\timeline\install-final.log"
.\tools\run_v33_installed_qa.ps1 -Major 33 -Scenario v381 -Output 'work/v3.8.1/active/timeline/final' -Wait
```

截图：`final/tracks.png`、`final/time-row.png`、`final/stage-card.png`。移帧数值、插值、冲突、位置锁、参数锁、撤销与重做由编辑器测试验证。OBS 验收覆盖实际安装载荷、Dock、十行轨道、纵向滚动、Alt 平移、数值框滚轮保护及舞台卡片。

安装器 SHA256：`F4E898E6CCCEACD363CCBED058542C8EF00420B18A6B828A26A426765927854C`。DLL SHA256：`E4DE4660A1BA93766817096CFD8F6BAB2FA3B6DCEA6E639B1196A2681CD50FF3`。
