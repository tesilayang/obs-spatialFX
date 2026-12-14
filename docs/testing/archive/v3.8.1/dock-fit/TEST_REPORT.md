# v3.8.1 · 镜头与动画宽度、舞台 FX 卡片

2026-12-12。证据：`archive/versions/v3.8.1/evidence/dock-fit/`。

| 项目 | 结果 | 证据 |
|---|---|---|
| 编译、7 组定向测试 | PASS | build-final.log、tests-final.log |
| 覆盖安装、隔离 OBS 33.0.1 验证 33/33 | PASS | install-verified.log、verified/installed-path.json、verified/dock-smoke.json、verified/obs-runtime.log |
| 原生 Dock 缩放、控件宽度与滚动 | PASS | 先请求 580 再请求 180 像素，记录按钮由 104 收到 60；结构与导入折叠时 Dock 停在 358，编辑器和视口均为 322。见 verified/narrow-camera.png、verified/editor-controls.png |
| 舞台卡片启用、展开、分组暂停和恢复、菱形选中轨道及显示进度、移除 | PASS | tests-final.log、verified/stage-card.png、verified/dock-smoke.json |
| QA 驱动移除、配置恢复 | PASS | cleanup-verified.json |

```powershell
.\tools\build.cmd
& shared/toolchain/third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe --test-dir build -V -R '^spatial-(editor-timeline|animation|timeline-object|fx-panel-scroll|fx-stage|v380-integration-model|model)$'
.\tools\run_v33_installed_qa.ps1 -Major 33 -Scenario v381 -Output work/v3.8.1/active/dock-fit/verified -Wait
```

安装与配置隔离步骤见 verify.ps1。安装器 SHA256：`BE501639897FF5F28BB8A40DDC0B3B02179C39115C55B404E5813010EBF28AE2`，DLL SHA256：`4C0CDC786885D4D3E60FDE16594AD982D2FB160011CE6F9C5156417AE6269EA6`。
