# v3.6.3 本机资源与 GPU 功率对照

日期：2026-11-14，Asia/Shanghai。范围：为推广演示第 36 页补充实际测量；未修改插件、安装器、说明书或线上仓库。

## 结果

OBS＋Spatial FX 相较 OBS＋Shoost：CPU 占用减少 **44.6%**，私有驻留内存减少 **50.2%**，最忙 GPU 引擎占用减少 **41.4%**。设备 GPU 功率从 **51.0W** 降为 **43.0W**，本机观察差值 **8.0W / 15.7%**。

| 指标 | 纯 OBS | OBS＋Spatial FX | OBS＋Shoost |
|---|---:|---:|---:|
| CPU 占用（%） | 6.82 | 6.16 | 11.12 |
| 私有驻留内存（MiB） | 782.7 | 815.9 | 1637.7 |
| 最忙 GPU 引擎（%） | 8.06 | 12.98 | 22.15 |
| GPU 功率（W） | 40.81 | 43.00 | 51.00 |
| OBS 帧渲染时间（ms） | 1.148 | 1.196 | 0.995 |

以上为每组 3 轮均值的中位数。减少比例＝（Shoost 方案－Spatial 方案）÷Shoost 方案。百分比变化和 CPU 百分点差值分别计算。

相较原始窗口基线，Spatial 工作流的私有驻留内存增加 **33.2MiB**，GPU 最忙引擎增加 **4.92 个百分点**，GPU 功率增加 **2.19W**，OBS 帧渲染时间增加 **0.048ms**。CPU 差值为 **-0.66 个百分点**；输出画面改变了 x264 编码复杂度，该差值包含编码，不用于推导插件自身 CPU 成本。

## 硬件和场景

- Ryzen 7 5800X，16 逻辑处理器；Radeon RX 6900 XT，16GB 显存；32GB 内存。
- Windows 10 Pro 10.0.19045；AMD 驱动 32.0.21045.20006。
- OBS 33.0.1 隔离便携环境；Spatial FX 3.6.3 已安装载荷；Shoost 0.18.1。
- 输出 1920×1080 / 60fps；单个 LAPLACE Persona 动态透明窗口。原始 WGC 客户区为 1920×1040，位于输出画布 `(0,20)`，无额外缩放。
- Spatial：FXAA、辉光、LED。辉光 radius=35、threshold=0.45、gain=2；LED spacing=6、fill=0.8、gain=2.5、glow=0.1；FXAA subpixel=0.5、threshold=0.1667。舞台灯光关闭。
- Shoost：用户恢复 `SaveScene.shoost`，保留辉光、LED、简单抗锯齿，关闭背景与色卡，Spout 输出至 OBS，实测输出为 1920×1080。
- 所有方案执行 x264 veryfast、6000kbps、AAC 160kbps 实际本地录制；不经过网络推流。
- 正式采样时不加载 QA 驱动；纯 OBS 基线不加载 Spatial DLL，Shoost 已退出。Shoost 对照中保留相同安装插件，Spatial 舞台不参与输出。

两套原生效果的画面不逐像素相同：当前辉光均产生较强白色高光；Shoost 的 LED 存在偏移暗色轮廓，Spatial 的 LED 作用于角色本体。此次记录同源、同类效果的实际工作流，不建立画质等同结论。

## 采样方法

每组先预热 15 秒，再进行 3 轮 30 秒资源采样。PDH 查询开销使实际轮长为下表记录的约 31 秒；资源采样数为 14～17。功率每秒采集一次，每轮运行 45 秒，只将资源采样起止时间内的 32～33 个功率值纳入统计。三组均在采样窗口内保持 60fps，渲染及编码丢帧均为 0。

CPU 为目标进程 TotalProcessorTime 的增量除以实际间隔和 16 逻辑处理器；一个逻辑处理器满载对应 6.25%。内存采用目标进程组合的私有驻留集，避免直接相加共享页。Shoost 方案合计 OBS 与 Shoost 两个进程，其他方案计 OBS。

GPU 引擎先按同一物理引擎合并目标进程，再取轮均值最高的引擎；不把不同引擎相加。Spatial 和基线最忙的是 High Priority 3D 引擎，Shoost 方案最忙的是 3D 引擎，详细名称保存在 JSON。该指标不是整块显卡利用率。Shoost 的进程显存计数出现超过板载容量的异常，未用于显存结论。

| 方案 | 轮次 | 实际资源采样秒数 | 资源 / 功率样本数 | CPU % | 私有内存 MiB | GPU 引擎 % | GPU W | fps | 渲染 / 编码丢帧 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 纯 OBS · 原始窗口 | 1 | 31.07 | 17 / 32 | 6.04 | 781.5 | 8.17 | 41.69 | 60.00 | 0 / 0 |
| 纯 OBS · 原始窗口 | 2 | 31.18 | 16 / 33 | 6.82 | 782.7 | 8.06 | 40.67 | 60.00 | 0 / 0 |
| 纯 OBS · 原始窗口 | 3 | 30.59 | 16 / 32 | 6.91 | 783.0 | 7.54 | 40.81 | 60.00 | 0 / 0 |
| OBS＋Spatial FX | 1 | 30.72 | 17 / 32 | 6.16 | 814.9 | 12.98 | 43.59 | 60.00 | 0 / 0 |
| OBS＋Spatial FX | 2 | 30.90 | 17 / 32 | 6.11 | 815.9 | 12.26 | 42.31 | 60.00 | 0 / 0 |
| OBS＋Spatial FX | 3 | 31.02 | 17 / 32 | 6.25 | 816.4 | 13.20 | 43.00 | 60.00 | 0 / 0 |
| OBS＋Shoost / Spout | 1 | 30.68 | 14 / 32 | 11.12 | 1652.9 | 22.15 | 51.00 | 60.00 | 0 / 0 |
| OBS＋Shoost / Spout | 2 | 30.85 | 14 / 32 | 11.29 | 1636.9 | 21.28 | 52.31 | 60.00 | 0 / 0 |
| OBS＋Shoost / Spout | 3 | 31.35 | 15 / 33 | 9.50 | 1637.7 | 22.89 | 48.94 | 60.00 | 0 / 0 |

| 方案 | 轮次 | 当天本地采样时间 |
|---|---:|---|
| 纯 OBS · 原始窗口 | 1 | 19:45:30—19:46:02 |
| 纯 OBS · 原始窗口 | 2 | 19:46:16—19:46:49 |
| 纯 OBS · 原始窗口 | 3 | 19:47:02—19:47:34 |
| OBS＋Spatial FX | 1 | 19:24:40—19:25:12 |
| OBS＋Spatial FX | 2 | 19:25:25—19:25:58 |
| OBS＋Spatial FX | 3 | 19:26:11—19:26:43 |
| OBS＋Shoost / Spout | 1 | 19:41:00—19:41:32 |
| OBS＋Shoost / Spout | 2 | 19:41:46—19:42:18 |
| OBS＋Shoost / Spout | 3 | 19:42:31—19:43:05 |

| 方案 | CPU 各轮均值范围 % | GPU 引擎各轮均值范围 % | GPU 功率各轮均值范围 W |
|---|---:|---:|---:|
| 纯 OBS · 原始窗口 | 6.04～6.91 | 7.54～8.17 | 40.67～41.69 |
| OBS＋Spatial FX | 6.11～6.25 | 12.26～13.20 | 42.31～43.59 |
| OBS＋Shoost / Spout | 9.50～11.29 | 21.28～22.89 | 48.94～52.31 |

## 功率口径与适用范围

功率由 AMD 官方 ADLX `IADLXGPUMetrics::GPUPower` 直接读取，单位 W。SDK 固定提交 `32b5a740d42295c5dfe9026b9f52683da0f3af91`，来源 `https://github.com/GPUOpen-LibrariesAndSDKs/ADLX`，许可证为 `ADLX SDK License Agreement.pdf`。辅助程序只调用只读接口，未调整频率、电压或功率策略；SDK 与编译工具均不加入演示包或产品。

传感器返回整张设备的 GPU 功率，包含 Persona、桌面等公共负载；板卡总功率接口在本机不支持。**整机功耗：BLOCKED**，缺少外接电表或可用的整机功率传感器。CPU 瓦数、显存瓦数、插座功率未测；15.7% 仅表示这次 GPU 传感器读数的对照变化。

用户暂停其他视频和动态程序后顺序测量，未采用随机交叉试验。后台 CPU 和非目标 GPU 引擎占用已记录，仍有波动；Shoost 第三轮系统总 CPU 均值低于前两轮，未删除该轮。现有数据用于本机演示，不能将 GPU 读数差值全部分摊为插件自身功耗，也不外推至其他电脑、参数组合或长期推流。

## 实际命令

工作目录：`E:\obs spartialFX develop`。`python.exe` 使用项目可用的 `C:/Users/admin/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe`。

```powershell
cmd /c work/showcase-v363/performance/build-power.cmd
python work/showcase-v363/performance/run_case.py product-spatial 3804
python work/showcase-v363/performance/run_case.py product-shoost 9464 5760
python work/showcase-v363/performance/prepare_baseline.py
python work/showcase-v363/performance/verify_baseline.py
python work/showcase-v363/performance/run_case.py product-baseline 1616
python work/showcase-v363/performance/aggregate.py
python work/showcase-v363/performance/export_results.py
& work/showcase-v363/performance/restore-environment.ps1
python docs/v3.6.3/showcase/build_showcase.py
```

功率助手的实际 MSVC 编译参数：

```text
cl /nologo /EHsc /std:c++17 /utf-8 /O2 /I adlx-sdk power.cpp adlx-sdk\SDK\ADLXHelper\Windows\Cpp\ADLXHelper.cpp adlx-sdk\SDK\Platform\Windows\WinAPIs.cpp /Fe:power.exe /link user32.lib
```

## 验证与证据

| 检查 | 状态 | 证据 |
|---|---|---|
| ADLX 助手真实编译与 GPU 功率读取 | PASS | `power-build.log`、各轮 `*-power.jsonl` |
| 最终安装 DLL、着色器及安装器关联 | PASS | `performance-results.json` 的 payload 与 evidence |
| 三方案各 3 轮实际录制与计数 | PASS | `product-*-report.json`、各轮 JSON/JSONL、recordings |
| 源画面、尺寸与实际输出核对 | PASS | `product-*-probe.png`、`product-*-output.png`、基线 preflight |
| 正式采样无 QA，基线无 Spatial DLL 和 Shoost | PASS | `product-*-modules.json` |
| OBS 与 Shoost 正常退出 | PASS | 四份 `*-exit.json`，ExitCode 均为 0；三份 OBS 日志末尾 memory leaks=0 |
| 原配置逐文件恢复、临时模块移出运行环境 | PASS | `environment-restored.json`；153 文件集合与 SHA256 相同 |
| 整机、CPU 或板卡总功率 | BLOCKED | 无对应传感器或电表 |
| 网络推流、长期稳定性、其他机器与无关产品功能 | NOT RUN | 本次仅局部工作流对照 |
| 插件与安装器重新编译 | NOT RUN | 本次未修改产品 |

全部原始记录在 `work/showcase-v363/performance/`。`performance-results.json` 为演示页内嵌的数值来源，`performance-rounds.csv` 为逐轮数据。个人角色输出仅保留在本机工作证据中，未嵌入可分享的演示页。

探索性数据、构图错误基线和被 Esc 中断的录制均保留，排除规则见工作目录 `EXCLUSIONS.md`。采样进程停止后正常结束录制；重试从第一轮重新采集。

## 载荷 SHA256

- DLL：`374b284c6509d1e36a7a2fb21abf9da86d2cb3c5567b42d21351edb72e924b5e`。
- 对应已发布安装器：`a707d741164b6156d9f75e30e64b36efae9cb6bb976876ad49963ab1033397e8`，位于 `dist/v3.6.3-release/OBS_Spatial_FX_V3.6.3_Setup.exe`。
- Shader 资产已与安装路径逐文件核对：

| 文件 | SHA256 |
|---|---|
| `AA_NOTICES.txt` | `82ab4fb4968c00cb1921db84ab5b4e235f7f1a79f6facb55388fe24297488be4` |
| `fx_blur.body` | `b285f86bbd93beb21401769d06da6bd6114ae650f379da0c4254e13ea3a5bd99` |
| `fx_common.body` | `e9f9cad6a4da6c58bebb7279b72824f690e2b6cb9243d87ad2fec321039eb906` |
| `fx_footer.body` | `89caa5cf86908b9b2971736cd9b3febce3bb84b665b6002d415529434c6199be` |
| `fx_smaa.body` | `c75672d9c3799683fb3ecfb8750a3370792cbd149bf923576bde1c8e5627d8cd` |
| `fx01.body` | `40914ef9347bc6c22162e01e2fe21182fd952a46655d4e408250a13157cd7cf5` |
| `fx02.body` | `660f8cb91a153e9bd8a1b89238f1d92ce3302f85b372f072432744fd1d5cb4c4` |
| `fx03.body` | `88de35fd07cf53e1e0868ed1ac2e6436d1ba4a71776b7ba8bae14b41ad95d9ee` |
| `fx04.body` | `bc86f10fa2e36bb87dbd55c70614c0bddc8bb510763698a3702f779adac6955c` |
| `fx05.body` | `f0c91f6a45a3d90bb2ee5b6f115ba35a521b8fd8121bc4fc0e68d861e1805475` |
| `fx06.body` | `ea96c0fd5971275ac55cc5d42dd4806e0f808ec97e98b018533b2b733b9a8061` |
| `fx07.body` | `ee2d512bb9f0086fb0363a4cb7305b537b90b12ef71a00209990de51719e2ab1` |
| `fx08.body` | `403ef12cfcdcf4c5a28b429a0a07030ecdbe6c4d06f7b274dc7e2514969223e6` |
| `fx09.body` | `c1b0cbf83226596e0820e54e90068885e65f045c1b416ea04fa1d8ce129ec5ce` |
| `fx10.body` | `d642ece56aa9d0db6d35a6ed4d0a2f7bcabe7ae641d650eef2a6d9abb0b6aa33` |
| `fx11.body` | `eb29c15002cb4255485e96cc42dc87af87953232317a25b6d59566af742dfa83` |
| `fx12.body` | `3d11b6cdbcff41c62bfc265c4e368977a623b55a7f352f1676165d14f54f170c` |
| `fx13.body` | `c6b1269b53e2309e25511813885fd37542aaffc227f2b2fdc322c1d4f10744a5` |
| `spatial.effect` | `fb932f0483b6ac1b0635fc6aff9db9ef1bc76d1a11b4ed329401d5a1dcfa012b` |
