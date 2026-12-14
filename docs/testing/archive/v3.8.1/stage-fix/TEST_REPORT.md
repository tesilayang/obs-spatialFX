# v3.8.1 舞台黑边与时间轴修复

证据：`archive/versions/v3.8.1/evidence/stage-fix/`。首次编译因测试局部变量重名中断，修正后执行以下命令。安装和隔离配置操作记录见 `verify.ps1`。

```powershell
.\tools\build.cmd
& shared/toolchain/third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe --test-dir build -V -R '^spatial-(editor-timeline|animation|timeline-object|fx-panel-scroll|fx-stage|v380-integration-model|model)$'
.\tools\run_v33_installed_qa.ps1 -Major 33 -Scenario v381 -Output work/v3.8.1/active/stage-fix/final -Wait
```

- 编译及定向测试 PASS，7/7。覆盖存档往返、旧轨道读取、黑边插值、轨道删除与撤销、锁定保护、滚轮分流。见 build-final.log、tests-final.log。
- 隔离 OBS 33.0.1 安装载荷 PASS，24/24。添加即出现黑边轨道、选中后显示进度、确认删除卡片及轨道。Alt 平移，Shift 不平移。镜头页最窄 404 px，内容和视口均为 392 px。见 final/dock-smoke.json、final/obs-runtime.log、final/narrow-editor.png、final/stage-card.png。
- 安装路径与资源校验 PASS，配置恢复和驱动移除 PASS。见 final/installed-path.json、cleanup-final.json。

安装器 SHA256：`D19E558AF89B09E0B1074AC1775E2CC7FFDC16320B6FCE62414BE99C351249EA`。DLL SHA256：`B9C410451EBD5C3D6511A5238D7D9AFD8A2C42EF17E08146FE43DF06C56AAFBF`。
