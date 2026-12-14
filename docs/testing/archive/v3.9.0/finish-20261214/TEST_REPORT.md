# OBS Spatial FX v3.9.0｜开发与回归报告

2026-12-14 · Windows x64 · 分支 `codex/v3.9.0` · HEAD `3be9d59a89477c6a833f9cbe93beeeaca494bb81`，含本地未提交改动。

**开发构建 PASS；最终两次离线回归均为 37/37。共享 OBS 实机和安装载荷验收 BLOCKED，未发布。** 37 项为 CTest 注册测试（包括工作区检查），不是 37 项实机用例。以下结论仅适用于本次构建。

## 本轮交付了什么

- 新建普通舞台以平面叠放为主。时间轴单入口勾选导入，上层优先，选行 Delete 先确认；选帧与整层删除分开。先显示摄像机与图层，折叠、接边、底板与插片在后方进阶区。灯光区分总开关、单灯照明和显示灯具。
- 镜头时间轴与图层时间轴独立编排。片段可拖动、裁剪、精确输入、拆分和撤销；保留联动暂停时的镜头相位，拆分不截短过渡，首段前保留静态环绕和朝向。旧工程单镜头动画保留原播放时钟和终点，编辑镜头编排后再转为独立时钟。
- 卡片每行一张，拖手柄调整顺序，Esc 取消。动效周期与换机周期独立；手动、秒数顺序/随机、BPM 顺序/随机共用机位库。自动时点其他卡即接管。机位可分别或统一配置硬切、黑场、白场、运动及毫秒数。构图预览为轮廓，不代替最终画面。
- 复用原节拍分析器，保存识别来源、首拍和标签。已联动媒体 UUID 改变时停止使用旧识别结果。同一 UUID 下替换文件、真实媒体与变速曲目不能仅凭离线测试作保证。

## 验收范围｜按计划编号追踪

表内 PASS 只覆盖明列的子项，不能用于把右侧整组验收勾为完成。实机项共用下文的 BLOCKED 原因。

| 计划 | 已执行及证据 | 仍需验证 |
|---|---|---|
| A1–A2 | NOT RUN：本轮驱动已加入勾选后取消导入检查，编译成功不代表执行 | BLOCKED：真实场景单选、多选、取消、超限、切场景与同源重复导入 |
| A3–A4 | PASS：`spatial-editor-timeline` 覆盖标尺 Delete 保护、整层确认与取消、撤销恢复关键帧 | BLOCKED：OBS 原来源、父子解绑、同源最后实例及焦点组合的完整流程 |
| A5 | PASS：`spatial-camera-program` 共面优先级重排、移动机位及重开；核心模型回归 | BLOCKED：多次导入与真实像素遮挡对照 |
| B1–B3 | PASS：模型 4 秒边界、12 秒循环、联动回绕、暂停相位、重叠拒绝、拆分、首段空档；Qt 弹窗拆分及撤销 | BLOCKED：宿主播放、跳转、裁剪和实际画面逐帧对照 |
| C1–C3 | PASS：五种触发组合，3 秒动效与 8 秒换机、模拟 120 BPM 每 4 拍在 60 秒触发 30 次、合成音频经原分析器驱动、媒体暂停与跳转 | BLOCKED：实际音频、隐藏 Dock 和输出帧误差 |
| C4–C6 | PASS：20 次切模式、手动接管和恢复、四类过渡模型、快速点卡、批量 460 ms 和整体撤销 | BLOCKED：黑白场、运动、朝向与残像的真实合成 |
| C7–C9 | PASS：Qt 单列拖卡和 Esc、撤销重做，顺序同步、排除机位、卡序及引用持久化 | BLOCKED：长列表跨屏滚动与正在出画时真实拖卡 |
| D1–D5 | PASS：`spatial-camera-panel-1/1.25/1.5` 在宽 360、520、850 下验证单列行矩形、预览取消、焦点保护及拖卡；结构、灯光、悬停回归 | NOT RUN：5 名新手限时试用。BLOCKED：整个 Dock 双页、灯具可见性、空间浮动与定位的实机走查 |
| E1、E3、E4 | PASS：旧版静态/短相机长舞台、保存重开、损坏引用保留有效段；装配、朝向、遮挡、工程文档单测 | BLOCKED：旧空间工程同帧截图、插片脚底与灯光绑定对照、迁移提示在 OBS 内显示 |
| E2 | PASS：8 机位 108,001 帧、模拟 30 分钟无调度漂移 | NOT RUN：1 台与 8 台各持续 30 分钟的 GPU 实测、掉帧、内存、显存和退出计数 |

## 复现、修正和证据

根目录执行 `tools/build.cmd` → `tools/test.cmd`。最终构建 `build-10.log`；连续两轮 `test-10.log`（14.83 秒）、`test-11.log`（14.38 秒），对应逐项输出 `ctest-10.log`、`ctest-11.log`。Qt 最小平台并非真实 OBS 窗口；离线日志中有 58 次未注册 OBS 前端回调的提示，真实场景行为须另验。没有借用旧 DLL 的实机结果。

| 排查记录 | 处理与复测 |
|---|---|
| `test-red.log` FAIL，33/34：拆分会缩短过渡 | 计算连续同机位、相位衔接的总长度；`test-1.log` 34/34 |
| `test-2.log` FAIL，36/37：旧相机内容终点丢失 | 不改原断言，恢复兼容时钟，补保存重开与首次编辑测试；`test-3.log` 至 `test-5.log` 均 37/37 |
| `test-6.log`、`test-7.log` FAIL：鼠标不在目标内或计时中移出 | 悬停用例改为等待指针静止并移动测试窗口，不再设置桌面指针。`test-8.log` 37/37，独立复测 `test-9.log` FAIL：未获得原生焦点 |
| 原生窗口激活时序 | 先确认原生窗口已显示再请求激活，保留命中、焦点、1 秒、边界与失焦关闭断言；`test-10.log`、`test-11.log` 均 PASS。以后仍需交互桌面和静止指针 |

## 共享 OBS 操作清单｜未执行

只读命令：`./tools/run_shared_qa.ps1 -Version 3.9.0 -Scenario camera`。注册场景 `v390`，唯一运行环境 `shared/runtime/obs33`（OBS 33.0.1）。本机 `qa-preview-final.json` 为完整清单，早期预览 `qa-preview.json` 已失效。以下 SHA256 和预览摘要只用于核对，不能代替授权。

| 对象 | 核对值 |
|---|---|
| 插件 DLL | `A24ADE27B323BC79C2AB700527F279BF18514F26842375687074578EB6B40D40` |
| QA 驱动 DLL | `0DB6DE88B97973EFCBBF7818D4DDE057FF0D4F9DB5414CCC90366146A05AA067` |
| 特效输入 | `31b1d1cda56ea4cbaa59321894f0ad7a8b123efc9fbf2f1e80fbb9875bd5ae74` |
| 开发构建的 Setup.exe，未验收 | `B801B256EE0C87625DD5C5C9DC86E58A041ACCBCF12724721BF5722948369CE0` |
| 本次只读预览摘要 | `AA97D0CFB89BA11CC16FDBA4BA59F344C115B8A31587A7F998DCD7D068310DB2` |

真实验收需另行同意临时移走同一共享运行目录内的 `config`（153 文件）、`plugins/obs-spatial-fx`（19 文件）、`plugins/spatial-qa-driver`（空目录）。会影响测试期间的共享运行环境。脚本将原件放在 `.shared-qa-originals`，以有归属标识的临时目录测试；退出后清掉自己创建的测试目录，原件逐项恢复，并与原指纹比对。异常时保留备份，不强杀、不盲删。执行前请在项目根目录重新预览，核对本机文件清单与摘要；按 `BUILDING.md` 由用户本人在交互终端追加 `-Execute -ApprovalDigest <当次完整摘要>` 并确认。输入变化需重新核对。

## 开发、清理和交接

- 已读根目录入口、开发、清理与构建标准、版本计划、空间契约和交接模板。范围：本地源码、测试、文档、当前构建与本轮归档；已有 Git 工作保留，不重置。接手时 `git status --short --branch` 原记录 246 行（含分支），结束复核 247 行，新增单列 `tests/camera_panel_tests.inc`；目录汇总不等同于文件级差异。
- `tools/guard.cmd preflight --stage develop --version 3.9.0 --json`、`audit --stage cleanup`、`preflight --stage cleanup --json`；结束对 `before.json`、`cleanup-before.json` 分别执行同阶段 `postflight --stage <阶段> --before <原基线> --json`。构建与测试另有各自的前后检。共享依赖直接复用，未下载、未安装、未写共享配置、未在 work 放 OBS 副本；未发现 OBS 进程、QA 残留驱动或备份。
- v3.8.0、v3.8.1 资产核验及待确认对象见同目录 `LEGACY_REVIEW.md`。本轮记录归入 `archive/versions/v3.9.0/evidence/finish-20261214/`，`deduplication.json` 对应同哈希记录，`ctest-final.log` 为中间第 5 轮记录，以第 10、11 轮为准。原始日志和配置清单仅限本机。
- `tools/guard.cmd preflight --stage package --version 3.9.0 --json` 返回 1：缺 `docs/testing/archive/v3.9.0/installed33/verification.json`。安装验收、正式打包 BLOCKED；需另行批准本版受控入口。提交、推送、标签及发布 NOT RUN。未将构建生成的安装器作为可发布包交付。
- 归档后复核 PASS：`after.json` 与 `cleanup-after.json` 均对原基线比对成功；`end-checks.json` 的 OBS 进程、work 副本、驱动目录内项目和 QA 备份均为 0。已移除本轮空测试目录及 6 个经逐字节哈希比对一致的冗余记录，原始阶段基线和去重映射保留。
