# 本地历史归档

`archive/` 保存已结束版本的工作文件、原始测试证据和不再用于当前开发的本地环境。此处不是正式发布包的存放位置，也不替代 Git 源码历史。

| 内容 | 位置 |
| --- | --- |
| 历史版本的脚本、构建记录、测试输出、配置快照 | `versions/<版本>/evidence/<业务>/` |
| 历史调研所用工作树、输入和结果 | `versions/<版本>/research/<业务>/` |
| 已不再用于当前验收的便携运行环境 | `environments/<环境名>/` |
| 非版本任务资料 | `tasks/<事项>/` |

配套文档按类型归档：调研报告在 `docs/research/archive/<版本>/<业务>/`，测试报告在 `docs/testing/archive/<版本>/<业务>/`，发布记录在 `docs/release/archive/<版本>/publication/`。正式安装包、源码包及发布清单只在 `releases/archive/<版本>/<变体>/` 保留。

开发版本以根目录 `CMakeLists.txt` 和 `AGENTS.md` 指向的标准为准；临时文件只放在 `work/v<当前版本>/active/<事项>/`。v3.8.0 的阶段证据与研究材料分别在 `versions/v3.8.0/evidence/` 和 `versions/v3.8.0/research/normal-compare/`。v3.8.1 快照在 `versions/v3.8.1/baseline-20261213/`，补充证据与路径映射在 `versions/v3.8.1/evidence/closeout-20261214/nonconfig-evidence.zip`。历史 work 只读。历史命令行仍记录原执行路径，报告正文和本索引标注归档后的证据位置。

完全相同的 OBS 配置基线快照集中保留一份；原快照路径、文件数、SHA256 树校验值和节省空间见 `snapshot-deduplication-manifest.json`。其余状态不同的测试前后配置均保留。
