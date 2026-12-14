# OBS Spatial FX v3.9.0｜旧版清理执行与实机验收交接

2026-12-14 · `codex/v3.9.0` · HEAD `3be9d59`。按本次针对上一份 `LEGACY_REVIEW.md` 的明确授权执行。既有报告保留不变，旧文件实际状态以本单为准。

## 旧构建与私有资料：PASS

| 对象 | 已执行动作 | 取回或恢复方式 |
|---|---|---|
| v3.8.1 Setup.exe | 清出 build 中 8,236,032 字节重复件，移除前后均核对保留件 SHA256 | `releases/archive/v3.8.1/local-20261213/OBS_Spatial_FX_V3.8.1_Setup.exe`，本地候选非正式发布 |
| v3.8.1 Setup.ilk | 移除 9,120,885 字节旧增量链接缓存 | 需要时依原基线重建；不保留字节级副本 |
| v3.8.1 Setup.pdb | 16,248,832 字节符号档案，先复制并校验，再清出 build | `archive/versions/v3.8.1/evidence/private-20261214/OBS_Spatial_FX_V3.8.1_Setup.pdb` |
| 旧测试配置 | 6 组、96 个文件、648,590 字节；42 个不同内容，压缩包内 38 个新内容、4 个引用既有证据 | `archive/versions/v3.8.1/evidence/private-20261214/config-snapshots.zip`，69,864 字节，依赖原证据库，不能只复制此包异机恢复 |

`build/` 共移出 33,605,749 字节（32.05 MiB）。扣除保留的符号及新增配置包，数据文件净减 17,287,053 字节（约 16.49 MiB），不含日志、报告和文件系统分配开销。继续参与 v3.9.0 测试的旧版回归对象未变。

配置归档 SHA256：`da46b4542524420169d152789bfb078e4220294ae10febb60be5691e409f9fec`。其 `path-map.json` 保存目录结构、相对路径、大小及 SHA256；`zip:` 指包内内容，`repo:` 指本仓库旧证据路径。将各路径还原到本次空目录，按组比对所有文件和目录（包括空目录），96/96 文件哈希与原件一致。仅根据文件反推目录数的检查遗漏空目录，未据此删除；改用完整目录映射复核 96 个文件和 105 个目录后，只移除本次临时还原树。新私有目录的 Windows 访问权限限当前用户及 SYSTEM，受 Git 忽略；不是加密压缩包。历史 work 133 个文件全部保留，未修改旧版原件。

## 共享实机：预览 PASS，执行 BLOCKED

只读入口 `./tools/run_shared_qa.ps1 -Version 3.9.0 -Scenario camera` 在清理前后两次返回相同摘要，和先前展示的 172 个文件、驱动、插件及特效输入一致。实际 EXE 为 `shared/runtime/obs33/bin/64bit/obs64.exe`，OBS 33.0.1，场景 `v390`。本地完整文件清单在 `archive/versions/v3.9.0/evidence/finish-20261214/qa-preview-final.json`。本轮未启动 OBS、未移动共享目录、未写配置。

本人在本地交互式 PowerShell 7 确认时，脚本才会将共享运行目录内的 `config`（153 文件）、`plugins/obs-spatial-fx`（19 文件）和 `plugins/spatial-qa-driver`（空目录）临时转至 `.shared-qa-originals`。结束后脚本核对原件、清除归属明确的测试目录、恢复原件并比对指纹。异常时停止并保留备份，不强杀或手删。保持 OBS 关闭；如摘要或清单发生变化，停止并重新核对。

```powershell
Set-Location -LiteralPath 'E:\obs spartialFX develop'
./tools/run_shared_qa.ps1 -Version 3.9.0 -Scenario camera -Execute -ApprovalDigest AA97D0CFB89BA11CC16FDBA4BA59F344C115B8A31587A7F998DCD7D068310DB2
```

按屏幕提示亲自输入。脚本的当次结果将出现在 `work/v3.9.0/active/shared-qa/` 的新批次；核对 `module.json`、`dock-smoke.json`、`restore.txt` 和 `postflight.json` 后才能评定实机结果。此项不是安装验收。

## 交接自检

读过入口、开发与清理规范、构建标准、计划、交接模板及上批清单。复验上批基线；本轮使用 `tools/guard.cmd audit --stage cleanup`，分别对 `develop`、`cleanup` 执行 `preflight` 和基于原件的 `postflight`。本轮记录在 `archive/versions/v3.9.0/evidence/approved-cleanup-20261214/`，含逐项哈希、去重去向、还原摘要、前后检及 QA 预览摘要。进程、运行树副本、残留驱动、备份均为零。未改产品源码或工具规则；未下载、安装、提交、推送或发布。本轮未重跑编译和离线测试，前批结果不作为实机证据。

归档后两项 postflight 均为 PASS；历史工作树、共享运行环境及插件配置指纹未变，Git 状态列表与本轮开始时一致。
