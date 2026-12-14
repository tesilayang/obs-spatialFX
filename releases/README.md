# 正式发布文件

正式发布资产按版本和发布变体保存在 `releases/archive/<版本>/<变体>/`。这里是安装包、源码包、符号包、证据包、清单和 SHA256 文件的正式副本位置。不同版本与发布变体的独有文件均保留；跨变体 SHA256 完全相同的单个资产只保存一份，`deduplication-manifest.json` 记录其规范路径。测试下载副本不在 `archive/versions/` 再保留一份。

`dist/v<当前版本>/` 只放当前候选资产，历史版本不得放回 `dist/`。`archive/v3.8.0/release-verified/` 为旧发布资产，`archive/v3.8.1/local-20261213/` 为本地候选包，后者不代表已发布。发布说明和发布过程报告位于 `docs/release/archive/<版本>/`，原始测试记录位于 `archive/versions/<版本>/evidence/`。

`deduplication-manifest.json` 记录从历史证据目录中移除的完全重复发布资产的 SHA256、保留路径和原副本路径。正式发布变体中的文件组保持完整。
