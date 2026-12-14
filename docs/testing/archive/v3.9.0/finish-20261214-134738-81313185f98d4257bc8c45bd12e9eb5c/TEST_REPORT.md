# Spatial FX v3.9.0 · 本地交付 PASS

批次 `finish-20261214-134738-81313185f98d4257bc8c45bd12e9eb5c` · 阶段 `complete`

本批通过的离线测试：37。本批通过且已复原的 OBS 检查：76。
安装验证：76 项；退出泄漏计数：0。dist 文件：7。对外发布：NOT RUN。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-134738-81313185f98d4257bc8c45bd12e9eb5c`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。

OBS 退出内存泄漏计数：0。仅反映本次退出，不替代长时间直播测试。

本次已核验实际加载的插件及 OBS 哈希、退出码、原件还原与驱动清除。
本机截图在证据目录 `qa/` 下；完整逐项检查见 `qa/dock-smoke.json`。

## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `e417cf4b88b3e04bac39f3639d3d1b7b25e37846d1480e32ecfd79faddacb98e`
- `build/spatial-qa-driver.dll` SHA256 `aff10ba0588a8626d8905a9a42baa3ff0f2ac43169b403e497839de8992251f1`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `354763b02ed2bd4ddef3e7a915179e8d721c209dfc19de28113ef014bd5dd332`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `f23bc407bd1a0dccbcc4b0ee2f142cfb8015845ff22b40716695451e1b543650`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `cde648e71c3641a0aaf4c7278578e0ff886d1250a0f12495e26b36349c58bc34`
本地安装：3.9.0 → 3.9.0，核对 24 项资源、67 个落盘文件，已验证 ProgramData 下实际模块。见 dist/v3.9.0/SHA256SUMS.txt。

共享原件复原及后检 PASS。本批未改变历史 work 指纹，历史迁移另查 cleanup 前后检查。
旧版构建文件组：0。
