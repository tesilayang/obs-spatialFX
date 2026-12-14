# Spatial FX v3.9.0 · 本地交付 PASS

批次 `finish-20261214-012845-f1158473cddd4cfc9552139fc5d7e17a` · 阶段 `complete`

本批通过的离线测试：37。本批通过且已复原的 OBS 检查：54。
安装验证：54 项；退出泄漏计数：0。dist 文件：7。对外发布：NOT RUN。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-012845-f1158473cddd4cfc9552139fc5d7e17a`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。

OBS 退出内存泄漏计数：0。仅反映本次退出，不替代长时间直播测试。

本次已核验实际加载的插件及 OBS 哈希、退出码、原件还原与驱动清除。
本机截图在证据目录 `qa/` 下；完整逐项检查见 `qa/dock-smoke.json`。

## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `d41207dc1d3921d3227bfeebf43dbb320891d4e61e2db75f6ab2f23b17101b86`
- `build/spatial-qa-driver.dll` SHA256 `0db6de88b97973efcbbf7818d4dde057ff0d4f9db5414ccc90366146a05aa067`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `6dad95eba039c1477c4368c7615b0676aa493a1de3e1f72b0a0d8155260a00d3`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `ea4ae6843a0383e80b2e286db8dc37c6419644f313db285a851b4818ab98ba3b`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `4b9f905155ebc7c1e4378b7a25c7ea8afa51d2226c2e9cbf394c2bdfe81b5dab`
本地安装：3.9.0 → 3.9.0，核对 24 项资源、67 个落盘文件，已验证 ProgramData 下实际模块。见 dist/v3.9.0/SHA256SUMS.txt。

共享原件复原及后检 PASS。本批未改变历史 work 指纹，历史迁移另查 cleanup 前后检查。
旧版构建文件组：0。
