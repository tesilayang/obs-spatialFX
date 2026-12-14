# v3.7.0 文档与发布记录

日期：2026-11-29。范围：更新 HTML 说明书和 README，发布本版既有验收载荷；产品代码本轮未改。

## 文档验证

- PASS：95项FX、13组、478项专有参数从本版源码构建；18种运动、22种遮罩、29项装饰脚本完整列出。
- PASS：真实截图逐图保留来源版本与SHA256；新增空间装配、跨墙地软影与交叉遮挡实测图。
- PASS：19项浏览器检查，桌面1440×1000与手机390×844；所有内嵌图可离线解码，目录、搜索、折叠、放大和八种交互示意可用；无JS错误，无HTTP请求。
- PASS：人工检查桌面、手机和实际软阴影图；动画均标注为讲解示意。
- NOT RUN：文档更新未重跑产品全量功能或性能测试。既有插件验收与哈希见 `TEST_REPORT.md`。

命令：

```text
node <guizang-page-skill>/scripts/render.mjs docs/v3.7.0/manual/USER_GUIDE.md docs/v3.7.0/manual/annotations.json docs/v3.7.0/manual/page-base.html --style swiss --theme ikb
python docs/v3.7.0/manual/build_manual.py
node docs/v3.7.0/manual/verify_manual.cjs
cmd /c "call msvc\setup_x64.bat >nul && third_party\cmake\cmake-4.4.5-windows-x86_64\bin\cmake.exe --build build --target spatial-setup --parallel 4"
```

浏览器结果：`manual/VALIDATION.json`。安装器仅README资源改变，其他22项资源保持首次验收字节；载荷核对由 `tools/package_v370.py` 执行。

## 发布校验

提交以线上main为父提交，保留既有历史；只提交源码、脚本和必要文档。标签 `v3.7.0` 必须指向对应源码提交，源码ZIP取该提交全树。Release文案仅列本版功能与修复。

`tools/publish_v370.py --verify` 核对线上main、标签、全源码树、README、开发标准、Release文案及资产名称、大小和SHA256，并通过GitHub资产API下载复核。执行结果保存为Release附件 `ONLINE_VERIFICATION.json`。安装包、说明书、源码、测试报告和校验值在同一Release提供。
