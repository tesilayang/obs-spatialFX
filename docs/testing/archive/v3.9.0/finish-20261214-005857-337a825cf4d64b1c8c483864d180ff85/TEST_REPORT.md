# Spatial FX v3.9.0 · 本地开发验收 PASS

批次 `finish-20261214-005857-337a825cf4d64b1c8c483864d180ff85` · 阶段 `complete`

本批通过的离线测试：37。本批通过且已复原的 OBS 检查：54。
安装载荷验收、正式打包与发布：NOT RUN。构建产物仅供本地开发验证。
本地证据：`archive/versions/v3.9.0/evidence/finish-20261214-005857-337a825cf4d64b1c8c483864d180ff85`。私有配置和日志不对外分发。

执行：`tools/finish.cmd` → `tools/build.cmd` → `tools/test.cmd` → `tools/run_shared_qa.ps1` → 清理及后检。失败即停，未执行的阶段不计通过。

OBS 退出内存泄漏计数：0。仅反映本次退出，不替代长时间直播测试。

本次已核验实际加载的插件及 OBS 哈希、退出码、原件还原与驱动清除。
本机截图在证据目录 `qa/` 下；完整逐项检查见 `qa/dock-smoke.json`。

## 本地构建与校验值

- `build/obs-spatial-fx.dll` SHA256 `a24ade27b323bc79c2ab700527f279bf18514f26842375687074578eb6b40d40`
- `build/spatial-qa-driver.dll` SHA256 `0db6de88b97973efcbbf7818d4dde057ff0d4f9db5414ccc90366146a05aa067`
- `build/OBS_Spatial_FX_V3.9.0_Setup.exe` SHA256 `496f199572cbc10c1d09ab30b8af4a1022a84df7b63a6655eb4251175718a149`
- `build/OBS_Spatial_FX_V3.9.0_Setup.pdb` SHA256 `d3770d872ec699cce8400dbeb5085c3f9e2acfd2adf907c39a031a2f84e1554d`
- `build/OBS_Spatial_FX_V3.9.0_Setup.ilk` SHA256 `3e6ea1029b54c7db836a5d4a1f14ec92e798c3df04358ad7672ea60f839eea24`

共享原件复原及后检 PASS。历史 work 原件未动。
旧版构建文件组：0。
