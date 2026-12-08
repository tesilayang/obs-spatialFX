# v3.8.0 粒子运动与光效修复

2026-12-08。全局和图层的粒子列表采用相同顺序：空间浮尘、十字闪光、散光灯、霓虹心形。已有实例继续按原类型标识读取。

| 修改文件 | 变化 |
|---|---|
| `src/generators_panel.cpp` | 两个入口统一显示顺序，与存档中的类型编号分开管理。 |
| `src/particle_renderer.cpp` | 四种粒子按种子、粒子编号生成独立方向和速度，在生成平面内运动。散光灯从中心向外渐隐。心形叠加彩色外晕、管光和近白灯芯。心形和十字可独立调整尺寸呼吸。 |
| `src/procedural_source.cpp` | 调整三种光效默认远近尺寸差；增加呼吸幅度 0～1、周期 0.25～12 秒。心形默认为 0.55、3.2 秒；十字默认为 0.48、2.8 秒。 |
| `tests/v380_particle_drift.py`、`tests/v380_particle_drift_controls.py` | 在已安装插件上采集舞台像素、检测位移与大小，检查两个原生面板入口和控件写入。 |

时间轴时间直接确定粒子位置，同一种子可重复定位。同一速度设置下，每颗粒子的基础速率在设置值的 0.30～1.70 倍间取值。风向和摆动继续叠加。尺寸呼吸独立于亮度闪烁，幅度 0 关闭缩放。三种装饰光效沿用同一粒子绘制通道。

## 真实画面与测试

- 基线 FAIL：旧安装版在关闭风和摆动后，9 个可追踪散光粒子全部向上，横向位移最大 0.14 像素。
- 最终版 PASS：相同采样条件下，10 个可追踪散光粒子的位移分布于四个象限。运动计算由四种粒子共用。
- 最终版 PASS：单颗散光灯在生成器透明度 1 时，实测 Alpha 峰值为 131/255。新旧舞台同帧对照见证据包 `comparison-final.jpg`。
- 最终版 PASS：在 960×540 舞台截图、基础大小 135、远近尺寸差 1、关闭呼吸的条件下，12 组种子中可测粒子的屏幕跨度分别为散光灯 7～194 像素、心形 7～235 像素、十字 5～183 像素。结果随种子和镜头变化。
- 最终版 PASS：关闭亮度变化，仅开启尺寸呼吸，实测心形和十字的最大可见面积分别是最小面积的 8.68 倍和 8.79 倍。呼吸幅度归零后，关闭其他动画的单颗粒子两次采样逐像素一致。
- 最终版 PASS：两处面板顺序、数值编辑、心形亮芯、默认形状与透明度、绘制管线检查。3 项关联 CTest 全部通过。附包保存原始截图、检查记录和进程日志。
- 最终版 PASS：将十字闪光的呼吸幅度设为 0.78、周期设为 4.25 秒，保存并重启 OBS 后，两项数值保持一致。两次隔离 OBS 均正常退出，已恢复 153 个测试配置文件并移除 QA 驱动。

## 1080p60 本机采样

Windows 10 22H2，OBS 33.0.1，D3D11，Ryzen 7 5800X、Radeon RX 6900 XT、32 GB 内存。单个横向往返运动的图层，先测基础场景，再同时开启四种粒子的默认效果。每组预热 3 秒、采样 15 秒。渲染耗时与 CPU 为 OBS 统计，内存为每组末次采样。

| 场景 | 平均帧率 | 平均渲染耗时 | OBS CPU | OBS 内存 | 渲染跳帧 |
|---|---:|---:|---:|---:|---:|
| 基础场景 | 60 fps | 0.472 ms | 0.23% | 1037.75 MiB | 0 / 901 |
| 四种粒子同开 | 60 fps | 0.573 ms | 0.36% | 1037.69 MiB | 0 / 901 |

功耗与直播编码压力测试：NOT RUN。

## 构建、安装与复核

工作目录为项目根目录。以下命令使用本轮测试目录与隔离 OBS。最终安装包 SHA256 为 `512D519E090B0C39F5519E449CC3130242202635D54327397B320A7A25D13618`。安装与实际加载的 DLL SHA256 为 `41F8FFD65846899B1DDB99B0BE86E94BA6760BF94F10F49238FEA25D7AB42A04`。

```powershell
cmd /c "tools\build.cmd 5 > work\v3.8.0\particle-drift\build-final.log 2>&1"
$w='work/v3.8.0/particle-drift'
$py='C:/Users/admin/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe'
powershell -NoProfile -File work/v3.8.0/implementation/install.ps1 -Label particle-drift/install-final
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output "$w/final-bridge"
third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe --test-dir build -R 'spatial-(fx-panel-scroll|v380-particles|v380-integration-model)$' --output-on-failure
& $py tests/v380_particle_drift.py "$w/final-bridge" "$w/after-final"
& $py tests/v380_particle_drift_controls.py "$w/final-bridge" "$w/controls-final"
& $py tests/v380_particle_optics.py "$w/final-bridge" "$w/optics-final"
& $py "$w/perf_final.py"
```
