# Spatial FX v3.9.0 · 本地交付 FAIL

批次 `finish-20261214-012429-c1edbc0979074337b5b3384e3921a396` · 阶段 `test`

本批通过的离线测试：0。本批通过且已复原的 OBS 检查：0。
安装验证：0 项；退出泄漏计数：未核实。dist 文件：0。对外发布：NOT RUN。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-012429-c1edbc0979074337b5b3384e3921a396`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。


## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `d41207dc1d3921d3227bfeebf43dbb320891d4e61e2db75f6ab2f23b17101b86`
- `build/spatial-qa-driver.dll` SHA256 `0db6de88b97973efcbbf7818d4dde057ff0d4f9db5414ccc90366146a05aa067`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `6dad95eba039c1477c4368c7615b0676aa493a1de3e1f72b0a0d8155260a00d3`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `ea4ae6843a0383e80b2e286db8dc37c6419644f313db285a851b4818ab98ba3b`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `4b9f905155ebc7c1e4378b7a25c7ea8afa51d2226c2e9cbf394c2bdfe81b5dab`
失败阶段及详情见本机 result.json；不得以已完成的早期步骤代替交付。
