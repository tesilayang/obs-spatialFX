# v3.8.0 发布记录

日期：2026-12-08。发布标签：`v3.8.0`。发布分支：`main`。开发分支：`codex/v3.8.0`。

## 整理内容

- 收录自动 HD-2D 材质、空间聚光灯、十类 FX、多重残像、局部降帧、多色渐变、转场与黑边。
- 合入后续卡片布局、滚动定位、光效边界、轮廓处理、残像闪烁、粒子归属、火焰和漂移粒子的修复。
- README 更新版本、下载入口、新版能力摘要、FX 分类和场景容量。
- Release 按功能详细列出新增、调整与修复；使用说明书保持原版本。
- 发布安装包、对应 Git 提交的源码 ZIP、载荷清单与 SHA256。

## 发布载荷

安装包 SHA256：`3BA0403B98BBBCA6F647D29C861916A38F295E8194B85012E35B98A48C25480E`。

DLL SHA256：`41F8FFD65846899B1DDB99B0BE86E94BA6760BF94F10F49238FEA25D7AB42A04`。

安装包内附的 README 随仓库简介更新，插件 DLL 与已验证的粒子修订版一致。24 项内嵌资源逐项核对，源码 ZIP 从发布提交生成。

## 实际执行

```powershell
cmd /c "tools\build.cmd 5 > work\v3.8.0\publication\build.log 2>&1"
third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe --test-dir build -R 'spatial-(fx-panel-scroll|v380-particles|v380-integration-model)$' --output-on-failure
powershell -NoProfile -File work/v3.8.0/implementation/install.ps1 -Label publication/install
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/v3.8.0/publication/bridge
python tests/v380_particle_drift.py work/v3.8.0/publication/bridge work/v3.8.0/publication/smoke
python tools/publish_v380.py HEAD
```

以上保留当时实际运行的命令和工作路径；对应运行材料现归档于 `archive/versions/v3.8.0/evidence/publication/`。历史输出不用于当前重跑。

构建完成，3 项关联 CTest 和 9 项最终安装载荷舞台检查通过。运行记录保存于 `archive/versions/v3.8.0/evidence/publication/`。功能专项记录见 `docs/testing/archive/v3.8.0/plugin-acceptance/TEST_REPORT.md` 及相邻的 v3.8.0 专项记录。

发布打包脚本核对已提交源码与测试源码、实际加载 DLL、着色器、安装资源及 ZIP 文件内容，记录发布提交与各文件摘要。线上资产下载复核记录保存在同一归档事项目录。
