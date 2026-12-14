# 工具入口

先读 [AGENTS.md](../AGENTS.md) 和 [BUILDING.md](../BUILDING.md)。每轮开发完成后直接运行 `finish.cmd`，自动执行构建、无界面回归、开发实机、受管升级、安装实机、还原、dist 交付及受管清理、出具报告。单步诊断使用 `guard.cmd`、`build.cmd`、`test.cmd` 和默认只预览的 `run_shared_qa.ps1`。`guard.cmd audit --stage develop` 可只读诊断。不要直接执行历史安装、打包、下载或临时测试脚本。供应不是构建步骤，维护共享文件前须单独确认清单和恢复办法。

## 历史工具链供应说明（非执行授权）

This toolset provisions a standalone MSVC compiler, linker, and Windows SDK without installing Visual Studio. It omits UWP/Store/WindowsRT components and targets native desktop development.

The standalone provisioner is `portable-msvc.py`. The toolchain is stored in `shared/toolchain/msvc/`, with downloaded installer payloads cached in `shared/toolchain/downloads/`. The default selects the newest available MSVC and Windows SDK.

You can list available versions with `py.exe portable-msvc.py --show-versions` and then pass versions you want with `--msvc-version` and `--sdk-version` arguments.

To use `cl.exe` and `link.exe`, run `shared/toolchain/msvc/setup_x64.bat` first. It updates `PATH`, `INCLUDE`, and `LIB`. `tools/build.cmd` does this automatically when the portable toolchain exists.

To use `clang-cl.exe` without the setup script, pass `/winsysroot shared/toolchain/msvc`.

