# OBS Spatial FX｜跨模型开发规范与验证记录

2026-12-13 · v3.9.0 · 分支 `codex/v3.9.0` · HEAD `3be9d59`，含原有未提交工作。本次只调整开发规范、工具和验证入口，不新增产品功能，不是版本发布验收。

## 交接要求

接手人先读根目录 `AGENTS.md`、`DEVELOPMENT_STANDARDS.md`、`BUILDING.md`、本版计划及相关架构契约；清理和归档前读 `WORKSPACE_CLEANUP_STANDARDS.md`。核对 Git 和原始授权，先执行 `tools\guard.cmd preflight --stage develop --json` 并保存成功基线，用正式入口操作，结束后 `tools\guard.cmd postflight --stage develop --before <原基线>`。失败保留现场，不能通过重做基线、修改规则、另建 OBS 或代替用户批准来消除错误。

- README、CLAUDE.md、GEMINI.md 和 Copilot 的仓库指令均指向 AGENTS.md，不各自另写规范。自检模板：`docs/architecture/AGENT_HANDOFF.md`。
- 构建与测试自动前检、执行和后检；任务和检查分别报告，任一失败返回非零。CMake 配置、默认构建和 CTest 增加工作区检查。旧安装验收、旧版打包与发布的直接入口已禁用。依赖核验默认只读。
- 共享 QA 按版本白名单选场景；默认仅预览。临时移动共享配置、插件和驱动目录须另行确认清单及还原方案，由本人在本地终端确认。后续模型不得代答。现有审批仅针对规范优化，不含实机写入、安装或发布。

## 本轮结果

原始证据目录：`archive/versions/v3.9.0/evidence/guardrails-20261213/`。以下文件名均相对此目录。

| 项目与命令 | 结果 | 证据 / 说明 |
| --- | --- | --- |
| 依赖复用：`python -B tools/bootstrap.py --verify-only` | PASS | `verify-final.log`：4 项归档哈希及模板提交一致。模板属另一构建账户，核验限定单次只读 Git 查询和确切目录，未改全局配置。 |
| `python -B -X utf8 tests/workspace_guard_tests.py` | PASS | `guard-tests.log`：18/18。覆盖硬链接、重解析点、改名副本、路径越界、遗留备份、失败后复核等；使用小型合成数据，不链接真实共享资源。`red.log` 为实现检查模块前的失败记录。 |
| `tools\build.cmd` | PASS | `build-verified.log`：共享工具链、前检、编译与后检。生成本地构建产物，未执行安装器。 |
| `tools\test.cmd` 首轮 | FAIL | `test-final.log`：33/34，`spatial-hover-help` 记录指针移出目标，任务失败返回非零，保护项复核仍执行。 |
| `tools\test.cmd` 整套复测 | PASS | `test-repeat.log`：34/34，含规范检查。未改动悬浮测试或放宽断言。18 项 Python 用例包含在一个 CTest 项中，不叠加计数。 |
| 错误 OBS_ROOT、错误版本、跨阶段或缺失基线、缺少安装验收证据 | PASS | `negative-checks.log`：构建、测试、前后检和交付检查分别按预期拒绝。拦截通过不代表打包通过。 |
| `./tools/run_shared_qa.ps1 -Version 3.9.0 -Scenario camera` 等 | PASS | `negative-checks.log`：camera、smoke、baseline 和旧开发入口均仅预览；3 个拟移动目录、172 个文件。`-Execute` 缺摘要或摘要无效均拒绝。 |
| 新共享 QA 的真实运行、临时替换与还原 | NOT RUN | 未获本次实机写入授权。未启动 OBS，未移动共享目录；旧报告不能证明新入口实机通过。 |
| 安装验收、正式打包、发布 | BLOCKED | 缺本版受控安装验收入口与凭据；package / release 前检均拒绝。不允许用旧版脚本代替。 |
| 开发、清理前后比对，重复资源检查 | PASS | `before.json`、`after.json`、`cleanup-before.json`、`cleanup-after.json`、`inspection.json`。OBS EXE、配置与插件、v3.8.0 / v3.8.1 旧 work 指纹一致。工作区检查覆盖 work、build、dist 内的受限文件名、硬链接、重解析点和清单内同哈希文件。 |

## 文件归属与边界

- 规范、工具、测试分别在根目录、`tools/`、`tests/`，交接模板和版本计划在 `docs/`。保留接手时已有的源码、旧归档和未提交变更。未执行还原、提交、推送、标签或发布。
- 本次构建和检查直接复用 `shared/`；`work/` 中 obs64.exe 数量 0，OBS 进程、共享驱动目录残留、QA 备份均为 0。没有下载、安装或变更系统 OBS。仅移除本事项生成的临时生成脚本、冗余日志及空测试目录，保留失败测试证据，未清理其他事项。
- 这些是仓库入口和执行检查，不是操作系统权限隔离。任意外部命令、未接入的历史工具、在检查之间发生又撤回的写入不能保证被发现。跨机器接手前须确保规范文件、新工具和清单随工作区一并传递；共享运行资源按清单另行提供，不入源码包。
- 下一步允许只读核查和已授权的本地开发。需要实际运行共享 QA 时，重新预览并逐项确认；未完成实机和安装验收前不可发布。
