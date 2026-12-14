# 构建与验收（v3.9.0 开发版）

先读 [AGENTS.md](AGENTS.md) 和 [开发与交付标准](DEVELOPMENT_STANDARDS.md)。Windows x64、VS2022/MSVC、C++17、Qt6、Python 3.12+；兼容性验收使用共享 OBS 33.0.1。在仓库根目录使用 PowerShell 7。`tools/guard.cmd` 优先使用 `PYTHON` 指定的解释器，再查本地随附 Python 和 PATH；不会自动安装。

## 每次接手与阶段切换

`audit` 只读诊断，不代替前后对比。`preflight` 成功后才可写，`postflight` 必须提供同仓库、同版本、同阶段的原始成功基线。不同事项用不同目录，勿覆盖上次记录。以下为开发阶段示例：

```powershell
git status --short --branch
$pre = & tools/guard.cmd preflight --stage develop --version 3.9.0 --json
if ($LASTEXITCODE -ne 0) { throw "$pre" }
$task = 'work/v3.9.0/active/issue-' + [guid]::NewGuid().ToString('N')
New-Item -ItemType Directory -Path $task -ErrorAction Stop | Out-Null
$pre | Set-Content "$task/before.json" -Encoding utf8 -ErrorAction Stop
# 仅执行已授权事项；失败也要复核。不要在此重生成 before.json。
$post = & tools/guard.cmd postflight --stage develop --before "$task/before.json" --json
$rc = $LASTEXITCODE
$post | Set-Content "$task/after.json" -Encoding utf8
if ($rc -ne 0) { throw "$post" }
git status --short --branch
```

阶段：`develop`、`build`、`test`、`qa`、`package`、`release`、`cleanup`。`tools/preflight_check.py`、`tools/workspace_audit.py`、`tools/postflight_check.py` 与 CMD 共用同一检查逻辑。读不到规范、标记错版、共享指纹变化、工作区运行时副本或链接、遗留备份等均停止，不自动修复。检查覆盖 `work/`、`build/`、`dist/`、指定共享路径、清单和版本标记；不是系统级文件监控。

## 本地构建和离线测试

```powershell
& tools/build.cmd
if ($LASTEXITCODE -ne 0) { throw 'build blocked or failed' }
& tools/test.cmd
if ($LASTEXITCODE -ne 0) { throw 'test blocked or failed' }
```

两入口自动前检、执行、后检和比较，保存控制台日志到本次事项目录。默认构建 phase 4，固定 `build/` 和 `shared/toolchain/`，`OBS_ROOT` 只能为空或指向仓库 `shared/runtime/obs33/`。CTest 包含规范回归测试。不能跳过包装脚本直调工具以绕过检查。`python -B tools/bootstrap.py --verify-only` 仅额外核实依赖包和模板，不下载、不解压。缺失或异常时核对 `shared/assets-manifest.json` 与 `tools/dependencies.json` 后报告，禁止自动供应、从外部 OBS 生成 SDK 或在 work 建运行树。

## 每次更新结束：自动验收与清理

执行者必须在仓库根目录运行 `tools\finish.cmd`（PowerShell：`& .\tools\finish.cmd`）。版本从 CMake 读取；升版时同步 `tools/qa_scenarios.json`，`finish` 选择该版本已登记的 `camera` 或 `smoke`。不得使用 baseline 代替完整集成。无需用户另行操作。只在版本或修复完成时运行，不在每次编译时占用 OBS。

- 本地前检 → `tools/build.cmd` → `tools/test.cmd` → 共享 QA 预览与本批摘要自动复核 → 开发实机与还原 → 载荷核对、受管升级与安装实机 → dist 校验 → 受管清理 → 后检与报告。任何实机前置失败不启动 OBS。源码与构建物在回归前后必须一致；启动后还须核对加载模块、驱动断言、退出码、OBS 退出泄漏计数为 0 及原件恢复。失败也要复核；不能恢复时保留原件、锁与现场，禁止强删、强杀或自动重试。
- 单独 `./tools/run_shared_qa.ps1 -Version 3.9.0 -Scenario camera` 只预览。Windows PowerShell 5.1 自动转至本机 PowerShell 7.4+；不满足要求则停止，不下载。对 OBS 测试子进程单独设置 HTTP(S) 离线代理，避免内置推流服务自动更新干扰退出计数；不改变系统、当前终端或用户 OBS 的网络设置。不把该措施当作操作系统网络沙箱。旧的手输摘要命令废止。仅自动流程传入本批标识和新鲜摘要。`shared/runtime/obs33/bin/64bit/obs64.exe` 是唯一允许的主程序；目录边界与故障处理见[清理标准](WORKSPACE_CLEANUP_STANDARDS.md)。
- 已完成批次的本机证据在 `archive/versions/v<版本>/evidence/finish-<批次>/`，报告在 `docs/testing/archive/v<版本>/finish-<批次>/TEST_REPORT.md`。异常时先查输出的阶段、返回码及 `work/v<版本>/active/` 中保留的现场。用户只看产物及结论；本地开发验证不冒充安装验收。

## 安装、打包与发布

`tools/finish.cmd` 是唯一的本地交付入口，无须用户代跑。`tools/delivery.py` 只供它调用。开发实机通过后校验 PE 全部 RCDATA 和回退安装器；仅在已登记安装目标 `C:\ProgramData\obs-studio\plugins\obs-spatial-fx` 上用本版 Setup `/SILENT` 原位升级。操作系统 UAC 必须由用户本人处理，拒绝则停止；不得强退 OBS、绕过权限、静默卸载或改动用户数据。安装器内部事务失败回滚；安装成功而后验失败时保留原包、日志与状态，报告实际版本，不擅自降级。

随后同一批次的 `run_shared_qa.ps1 -Installed` 仅为子进程配置安装器相同的 portable33 路径。现场不复制开发 DLL，检查实际加载绝对路径、哈希、版本、完整断言、退出与还原。开发与安装两轮均执行 qa 前后核对。通过才生成 `docs/testing/archive/v3.9.0/installed33/verification.json`，包阶段另做 package 前后检查。不得手写结论或使用旧版验收入口。

`dist/v3.9.0/` 必须有 Setup.exe、源码 ZIP、脱敏证据 ZIP、说明、变更记录、载荷清单及 SHA256SUMS；文件和清单逐个读回。结束时按清理标准归档已关闭事项，核对 `work/`、`build/`、`dist/` 并完成交接。正式发布须另行明确授权。
