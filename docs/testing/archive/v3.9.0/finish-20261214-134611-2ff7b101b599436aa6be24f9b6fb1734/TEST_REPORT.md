# Spatial FX v3.9.0 · 本地交付 FAIL

批次 `finish-20261214-134611-2ff7b101b599436aa6be24f9b6fb1734` · 阶段 `qa`

本批通过的离线测试：37。本批通过且已复原的 OBS 检查：0。
安装验证：0 项；退出泄漏计数：未核实。dist 文件：0。对外发布：NOT RUN。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-134611-2ff7b101b599436aa6be24f9b6fb1734`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → 开发实机 → 覆盖安装及安装实机 → dist 校验 → 清理及后检。失败即停，未执行的阶段不计通过。


## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `912537ffba5405326ee22f94dd802c57cc326c36fa26ba715f27bba47f8cd8ab`
- `build/spatial-qa-driver.dll` SHA256 `aff10ba0588a8626d8905a9a42baa3ff0f2ac43169b403e497839de8992251f1`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `c3dc7d449abc4478c6fb775ed4629bee6e5498a3386c78abb20a5e3af9d1a4de`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `d9e068b54c98bdefde233f721f96806cdd0aeaf2c0d27c0368c4738b3a49c59a`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `94903ea91574e1312a9955330f94f74854a81244912c7dc3e298747b34dc19d4`
失败阶段及详情见本机 result.json；不得以已完成的早期步骤代替交付。
