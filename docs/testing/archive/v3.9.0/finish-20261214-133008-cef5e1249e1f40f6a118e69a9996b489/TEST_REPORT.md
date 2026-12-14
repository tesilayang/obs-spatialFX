# Spatial FX v3.9.0 · 本地交付 PASS

批次 `finish-20261214-133008-cef5e1249e1f40f6a118e69a9996b489` · 阶段 `complete`

本批通过的离线测试：37。本批通过且已复原的 OBS 检查：67。
安装验证：67 项；退出泄漏计数：0。dist 文件：7。对外发布：NOT RUN。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-133008-cef5e1249e1f40f6a118e69a9996b489`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。

OBS 退出内存泄漏计数：0。仅反映本次退出，不替代长时间直播测试。

本次已核验实际加载的插件及 OBS 哈希、退出码、原件还原与驱动清除。
本机截图在证据目录 `qa/` 下；完整逐项检查见 `qa/dock-smoke.json`。

## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `d1a99acf9c1bb3df55dfc2a59cdcdd1302f40950c53b515aba326a80c6074c7d`
- `build/spatial-qa-driver.dll` SHA256 `3421c284b8b98bcab90bdbe165b3a53374df358b1cbf15ff1cdd113f9240471f`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `b7d12230af64c15f73785d8bf476919cbf22b4990fc5c22de63f64ace0e3adda`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `37e6f41f0e371a4b535eaaf5292a6eba30230b10be9613311283d68a17882b3f`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `41a1f42723f8257edaa306fd1fe98b786a09e1cc4f2b90c1f9469ac1cf299ecb`
本地安装：3.9.0 → 3.9.0，核对 24 项资源、67 个落盘文件，已验证 ProgramData 下实际模块。见 dist/v3.9.0/SHA256SUMS.txt。

共享原件复原及后检 PASS。本批未改变历史 work 指纹，历史迁移另查 cleanup 前后检查。
旧版构建文件组：0。
