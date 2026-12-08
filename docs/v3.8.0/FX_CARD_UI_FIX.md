# v3.8.0 FX 卡片与顶部入口修复

“导入图层”使用加号图标和文字。原来的“已启用”是显示筛选，现标为“仅看已启用”。开启和关闭筛选均保留效果状态。

“粒子与生成 · 独立对象”在空场景和已有素材时均显示在固定工具区。首次进入时收起。点击会把生成器面板带到按钮下方，再次点击收起。图层列表可以独立滚动。

图层沿用 v3.7 的外框和绿色选中图标。每个展开的大类使用独立内框，多个组按点击顺序叠放。继续使用 v3.8.0 的十类、既有复选框和参数编辑器。

## 文件

- `src/fx_panel.cpp`、`src/fx_panel.hpp` 实现顶部入口、筛选说明、生成器展开和卡片样式。
- `src/dock.cpp` 将固定工具区和可滚动的内容区放在同一 FX 标签页。
- `tests/fx_panel_ui_tests.cpp`、`tests/v380_fx_cards.py` 验证滚动、折叠、独立筛选和多组卡片。

## 2026-12-08 专项验证

| 项目 | 状态 | 记录 |
| --- | --- | --- |
| VS2022 x64 编译插件和安装器 | PASS | build.log |
| FX 面板 CTest | PASS | tests.log |
| 执行安装器覆盖升级 | PASS | install.json，构建 DLL 与 ProgramData 一致 |
| 隔离 OBS 33.0.1 加载安装载荷 | PASS | bridge/installed-path.json、bridge/obs-runtime.log |
| 空页入口、原位展开与收起、卡片叠放、筛选状态、滚动后固定入口及展开定位 | PASS | native/checks.json 共 8 项；bridge/01 至 07 为 OBS 截图 |
| OBS 正常退出、清除 QA 驱动、恢复 153 个隔离配置文件 | PASS | bridge/exit-status.json、cleanup.json |
| GPU 性能与工程导入导出回归 | NOT RUN | 改动限于 FX 面板显示和滚动布局 |

实际编译及主要验收命令如下。

```powershell
cmd /c "tools\build.cmd 5"
& third_party/cmake/cmake-4.4.5-windows-x86_64/bin/ctest.exe --test-dir build -R '^spatial-fx-panel-scroll$' --output-on-failure
powershell -NoProfile -File work/v3.8.0/implementation/install.ps1 -Label fx-cards/install
powershell -NoProfile -File tools/run_v33_installed_qa.ps1 -Major 33 -Scenario v34-hold -Output work/v3.8.0/fx-cards/bridge
& 'C:/Users/admin/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe' tests/v380_fx_cards.py work/v3.8.0/fx-cards/bridge work/v3.8.0/fx-cards/native
```

安装包 SHA256 为 `FC3C1EA1AEDEFCEE1BAA5D089F359F4F32A1CA36F7E65960E095C003F32383C2`。插件 DLL SHA256 为 `2B38E0FEB59998430F5163EF8958AD04BF8C420BE20DB6798F449CB83712B4D1`。安装器内嵌资源、源码及运行证据见同批交付的清单与归档。
