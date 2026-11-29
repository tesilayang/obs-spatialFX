# v3.7.0 说明书维护

正文为 `USER_GUIDE.md`。FX 参数从当前 `src/fx_catalog*.inc` 抽取；预设脚本从当前 `src/presets/composer.cpp` 抽取。目录含 95 项 FX、478 个专有参数及 18 / 22 / 29 项运动、遮罩、装饰定义。

## 重建

1. 修改正文后执行归藏 Page 渲染：`node <guizang-page-skill>/scripts/render.mjs docs/v3.7.0/manual/USER_GUIDE.md docs/v3.7.0/manual/annotations.json docs/v3.7.0/manual/page-base.html --style swiss --theme ikb`。
2. 将正文 SHA256 写入 `page-base.sha256`。
3. 执行 `python docs/v3.7.0/manual/build_manual.py`。
4. 执行 `node docs/v3.7.0/manual/verify_manual.cjs`。需要 Playwright；默认使用系统 Edge。

普通重建使用已入库 Page 底稿，无需技能。最终 `index.html` 内置截图、CSS 和 JS，无在线字体，可单文件离线分发。

`SCREENSHOT_PROVENANCE.json` 记录逐图来源、版本和校验值。v3.7.0 装配图来自实际 OBS 33.0.1 验收；未变功能保留 v3.6.3 / v3.4.1 示例。八种 HTML 交互仅为操作示意。

`runtime_defaults_and_ranges_crosschecked=false` 表示本轮未重新导出运行时完整目录；参数表已从本版源码重建。浏览器验证不作为新的 OBS 运行验收。
