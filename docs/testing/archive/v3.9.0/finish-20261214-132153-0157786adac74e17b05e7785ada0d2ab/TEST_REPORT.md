# Spatial FX v3.9.0 · 本地交付 FAIL

批次 `finish-20261214-132153-0157786adac74e17b05e7785ada0d2ab` · 阶段 `qa`

本批通过的离线测试：37。本批通过且已复原的 OBS 检查：0。
安装验证：0 项；退出泄漏计数：未核实。dist 文件：0。对外发布：NOT RUN。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-132153-0157786adac74e17b05e7785ada0d2ab`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。


## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `223b3c02e1eaf486b4e8d2a092a4048965d86bf2cb14b865e4338c8055867df1`
- `build/spatial-qa-driver.dll` SHA256 `e2c7d49d081d6fc36b8269d2d9d370484d74c21d71a684725444eeac680f60d8`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `8d7669d174ac532410dcb69cc3853bd33d0dda47b3ae3c3ce8f0bd75200856c5`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `9f38b00c0779a20920b7918865d237cbbf0aa016b55a3ac32b47728293d34161`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `e6c3fc54d685cef98a6b684768dea657fc3c2e8c01d7669f0e28ad94788d2ad2`
失败阶段及详情见本机 result.json；不得以已完成的早期步骤代替交付。
