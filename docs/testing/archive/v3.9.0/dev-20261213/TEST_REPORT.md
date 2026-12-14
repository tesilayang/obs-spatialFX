# OBS Spatial FX v3.9.0 · 阶段验证记录

**2026-12-13 · Windows x64 · OBS 33.0.1 · 开发 DLL，不是安装包验收。**

新建普通舞台的共面叠放已在实际 GPU 输出验证：重叠处最初为蓝色 `#0000ff`，把原首行拖到下一行后变为红色 `#ff0000`。两层 Z 均为 0，不再需要手填层序。该验证不推断旧工程与全部空间场景已经通过。

## 执行与结果

以下命令从项目根目录执行；原始证据根为 `archive/versions/v3.9.0/evidence/dev-20261213/`。文件及去重映射列在 `manifest.json`。

| 检查 | 结果 | 证据与范围 |
|---|---|---|
| `python tools/bootstrap.py --verify-only` | PASS | `checks/shared-deps.log`；4 个依赖哈希及模板提交 |
| `tools/build.cmd` | PASS | `checks/build6.log`、`build7.log`、`build8.log`，含后续测试增量构建 |
| `tools/test.cmd` | PASS | `checks/final-test.log`，32/32，11.77 秒 |
| `ctest --test-dir build -R 'spatial-hover-help\|spatial-camera-program' --output-on-failure --repeat until-fail:3` | PASS | `checks/repeat.log`，两项各连续 3 次通过 |
| `./tools/run_v390_dev_qa.ps1` | PASS | `obs33/dock-smoke.json`，52 项断言，0 失败；含控件、截图、GPU 读回，非 52 个完整验收用例 |
| 加载路径及退出后还原 | PASS | `obs33/module.json`、`obs33/restore.txt`、`obs33/originals.json`；退出码 0，172 个原文件及共享 EXE 校验一致，驱动目录为空 |
| `./tools/run_v390_dev_qa.ps1 -DriverOnly` | PASS | `driver-only/module.json`、`driver-only/obs.log`；该对照仅加载 QA 驱动、不加载 Spatial FX，退出码 0 |
| 退出日志零泄漏 | FAIL | 插件实测与不含插件的对照日志均为 `Number of memory leaks: 1`。无法据此确定来源，仍需排查。 |
| 真实用户试用、持续 30 分钟、旧工程全量对照、安装载荷验收 | NOT RUN | 不以单元测试、截图或短时运行替代 |

**复测说明**：初测发现媒体首拍之前会提前切换、撤销镜头修改会回退图层播放状态，已修复并加入回归。悬浮提示测试曾出现窗口尚未就绪或提示未显示的失败，增加原生焦点与指针前置检查后保留原显示断言。新增循环动效测试首轮未启用曲线，修正测试夹具后复测。早期试验与失败日志不作为最终通过证据。

## 共享目录与旧版

- 实际启动 `shared/runtime/obs33/bin/64bit/obs64.exe`，未覆盖系统安装。测试后关闭实例，原配置与插件均已恢复。本次创建的五棵临时运行时目录已移除；其公共文件原为硬链接，不按五套 OBS 容量计算。`work/v3.9.0` 中没有 OBS 可执行文件。详见 `checks/cleanup.json`。
- 旧版 `archive/versions/v3.8.1/baseline-20261213/` 含 963 文件的源码与文档快照及清单；本地候选包在 `releases/archive/v3.8.1/local-20261213/`。未创建外部发布。
- 实测 DLL SHA256：`c6cb461cc7c7ac82cee52d783ee20fb72777d2ed311374a74aeccf87228a6030`。着色器 SHA256：`e57962e735446b67bce8765a390251ff86fc97a40d8fbe6aa6adfd41d6f9c444`。

## 与计划的对应关系

以下按**完整场景**记录，不将部分覆盖折算为 PASS。各组已完成的是上表独立测试，仍需以下验收。

| 编号 | 完整场景 | 已核对与剩余工作 |
|---|---|---|
| A1–A2 | NOT RUN | 已验证多选及空选择阻止；补取消、31 层边界、切场景及重复实例 |
| A3–A4 | NOT RUN | 实机验证取消、确认、保留原来源、撤销；单测覆盖带帧撤销。补锁定父层、输入焦点及原项可见性组合 |
| A5 | NOT RUN | 共面、拖动和真实像素已通过；补分批导入、移动镜头及持久化重开 |
| B1–B3 | NOT RUN | 片段边界、拒绝重叠及 12 秒循环已有模型测试；补实际 30 秒舞台、解除联动、完整拖裁拆分 |
| C1–C3 | NOT RUN | 已测秒数、随机、BPM 与循环；模拟 60 秒共 30 次，实机验证一次回绕。补实际音频识别、收起 Dock 和逐帧时差 |
| C4–C6 | NOT RUN | 切换模式保持画面、过渡中点、整体设置及一次撤销已测；补 20 次模式切换、快速切镜及转场输出逐帧检查 |
| C7–C9 | NOT RUN | 单列拖动、顺序与计时、排除卡、机位序列化已测；补跨屏、撤销/重做和真实重开 |
| D1–D5 | NOT RUN | 实机验证灯光状态提示、折叠与页面截图；补新手试用、DPI、灯具显示、空间定位和浮窗 |
| E1–E4 | NOT RUN | 旧格式及模型回归不替代真实工程、插片、绑定与 30 分钟稳定性对照 |

## 实机检查明细

1. PASS — add image fixture
2. PASS — add image fixture
3. PASS — button available: spatial.create-stage
4. PASS — no manual priority or legacy bulk import
5. PASS — lighting guide and collapsed advanced fields
6. PASS — lighting guide follows master switch
7. PASS — assembly collapsed for 2D workflow
8. PASS — button available: spatial.import-layers390
9. PASS — selection required
10. PASS — two common-plane layers, row zero in front
11. PASS — GPU readback of plugin output
12. PASS — top row pixel: #0000ff
13. PASS — two common-plane layers, row zero in front
14. PASS — GPU readback of plugin output
15. PASS — top row pixel: #ff0000
16. PASS — Delete defaults to cancel
17. PASS — cancel Delete keeps both layers
18. PASS — Delete defaults to cancel
19. PASS — confirmed Delete removes one layer
20. PASS — original OBS source retained
21. PASS — button available: spatial.undo32
22. PASS — undo restores layer in live OBS
23. PASS — dedicated camera editor outside layer timeline
24. PASS — button available: spatial.clip-add390
25. PASS — button available: spatial.camera-copy390
26. PASS — button available: spatial.camera-edit390
27. PASS — per-shot camera keyframe editor
28. PASS — button available: spatial.clip-add390
29. PASS — button available: spatial.camera-copy390
30. PASS — independent copied camera rig
31. PASS — camera timeline screenshot
32. PASS — button available: spatial.camera-mode390
33. PASS — one horizontal camera card per row
34. PASS — dragging by handle reorders the cards
35. PASS — drag does not cut or change timeline clips
36. PASS — manual camera changes actual GPU output
37. PASS — button available: spatial.auto390
38. PASS — BPM sequence wraps from bottom card to A
39. PASS — button available: spatial.auto390
40. PASS — button available: spatial.batch390
41. PASS — batch transition applied to all three cameras
42. PASS — button available: spatial.undo32
43. PASS — one undo reverts the entire transition batch
44. PASS — native dock content exists
45. PASS — expected native tabs exist
46. PASS — content is inside OBS QDockWidget
47. PASS — real dock tab 0 screenshot
48. PASS — real dock tab 1 screenshot
49. PASS — real dock tab 2 screenshot
50. PASS — real dock tab 3 screenshot
51. PASS — real dock tab 4 screenshot
52. PASS — real OBS main window screenshot
