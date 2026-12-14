# Spatial FX v3.9.0 · 本地交付 PASS

批次 `finish-20261214-164141-8c1dca5120b3433c9382396b41ba83ef` · 阶段 `complete`

本批通过的离线测试：37。本批通过且已复原的 OBS 检查：76。
安装验证：76 项；退出泄漏计数：0。dist 文件：7。对外发布：NOT RUN。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-164141-8c1dca5120b3433c9382396b41ba83ef`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。

OBS 退出内存泄漏计数：0。仅反映本次退出，不替代长时间直播测试。

本次已核验实际加载的插件及 OBS 哈希、退出码、原件还原与驱动清除。
本机截图在证据目录 `qa/` 下；完整逐项检查见 `qa/dock-smoke.json`。

## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `e417cf4b88b3e04bac39f3639d3d1b7b25e37846d1480e32ecfd79faddacb98e`
- `build/spatial-qa-driver.dll` SHA256 `aff10ba0588a8626d8905a9a42baa3ff0f2ac43169b403e497839de8992251f1`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `a73eb4bddd0ca9d79c37c316862da396c02c64899434a61f6829b6fcf4c3384c`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `47207e16938eb4ee6bca457668fc2867e453fc8cd9161d508d88ea9cd6adf6f3`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `5b36674617038d94f1f2ee737c3f083d75b6cc001790abc93725ba33dd932f47`
本地安装：3.9.0 → 3.9.0，核对 24 项资源、67 个落盘文件，已验证 ProgramData 下实际模块。见 dist/v3.9.0/SHA256SUMS.txt。

共享原件复原及后检 PASS。本批未改变历史 work 指纹，历史迁移另查 cleanup 前后检查。
旧版构建文件组：0。
