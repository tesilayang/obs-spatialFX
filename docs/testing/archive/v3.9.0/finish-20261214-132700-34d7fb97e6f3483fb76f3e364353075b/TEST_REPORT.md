# Spatial FX v3.9.0 · 本地交付 PASS

批次 `finish-20261214-132700-34d7fb97e6f3483fb76f3e364353075b` · 阶段 `complete`

本批通过的离线测试：37。本批通过且已复原的 OBS 检查：66。
安装验证：66 项；退出泄漏计数：0。dist 文件：7。对外发布：NOT RUN。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-132700-34d7fb97e6f3483fb76f3e364353075b`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。

OBS 退出内存泄漏计数：0。仅反映本次退出，不替代长时间直播测试。

本次已核验实际加载的插件及 OBS 哈希、退出码、原件还原与驱动清除。
本机截图在证据目录 `qa/` 下；完整逐项检查见 `qa/dock-smoke.json`。

## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `223b3c02e1eaf486b4e8d2a092a4048965d86bf2cb14b865e4338c8055867df1`
- `build/spatial-qa-driver.dll` SHA256 `94db23585a19531134bc89b68611200e747ead42d1e62cc49c48771382e2ed16`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `8d7669d174ac532410dcb69cc3853bd33d0dda47b3ae3c3ce8f0bd75200856c5`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `9f38b00c0779a20920b7918865d237cbbf0aa016b55a3ac32b47728293d34161`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `e6c3fc54d685cef98a6b684768dea657fc3c2e8c01d7669f0e28ad94788d2ad2`
本地安装：3.9.0 → 3.9.0，核对 24 项资源、67 个落盘文件，已验证 ProgramData 下实际模块。见 dist/v3.9.0/SHA256SUMS.txt。

共享原件复原及后检 PASS。本批未改变历史 work 指纹，历史迁移另查 cleanup 前后检查。
旧版构建文件组：0。
