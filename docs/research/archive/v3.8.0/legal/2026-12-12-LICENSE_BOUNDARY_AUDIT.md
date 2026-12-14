# 当前仓库法律授权边界审查（维持 GPLv2）

日期：2026-12-12。审查基准 HEAD：3be9d59a89477c6a833f9cbe93beeeaca494bb81，加当前未提交工作树。仅新增本报告及审查证据；未修改 LICENSE、源码、模型许可清单或发布资产。工作区已有整理改动未撤销。

## 结论与审查限度

在已核对的构建目标、第三方声明、当前安装器资源定义及本地 v3.8.0 正式资产中，未发现必须为现有产品升级 GPLv3 的明确冲突。此结论是基于文件证据的许可审查，不是对全部原创性、专利、商标、版权归属或全球司法辖区作法律保证，也不是对未经审查的未来神经推理集成放行。

项目 GPLv2 只适用于有权以该协议许可的项目部分；不能自动覆盖第三方代码、Qt/OBS、模型权重、用户立绘、截图中的第三方作品或外部运行时。GPLv2 允许商业用途和收费分发；分发组合程序须履行许可及对应源码等要求，不应在 GPL 代码上另加禁止商用/禁止再分发条款。依据：GPLv2 第1～3、6节，证据目录 gpl2-local-license.txt（本地 LICENSE 副本）；官网正文另一次读取成功，但归档请求发生TLS超时，sources.json保留该失败。

## 1. 当前产品的许可边界

| 对象 | 本地证据 | 许可判断与边界 |
| --- | --- | --- |
| 项目原创源码、shader、安装器 | LICENSE 是 GPLv2 正文；README.md 许可段写 GPL v2 | 保持 GPLv2。未找到清晰的项目整体 GPL-2.0-only / GPL-2.0-or-later 声明，不能仅凭 LICENSE 附录范例就认定 or-later，也不能在本次审查中擅自选择 only。建议由版权人后续明确 |
| OBS libobs/frontend | CMakeLists.txt 导入并动态链接 obs/obs-frontend-api；官方33.0.1 obs.h 声明 GPLv2-or-later | 允许选择 v2 这条许可路径；没有因为 OBS 必须升级到 v3 的证据。OBS 整包其他组件不因此全部变成 GPLv2 |
| Qt Core/Gui/Widgets | CMakeLists.txt 的 Qt6 三模块；本地开发头与 qtcoreversion.h 为6.8.3；三个代表头均有 LGPL3 OR GPL2 OR GPL3 选项 | 当前三模块存在 GPLv2 路径。不能笼统把 Qt6 当作 LGPLv3-only；也不能外推所有 Qt6 模块都允许 GPLv2。运行时由 OBS 提供，安装器资源未含 Qt DLL；未随包带 DLL 不代表可以忽略实际链接与头文件许可 |
| miniz 3.1.0 | src/project/vendor/miniz/LICENSE、NOTICE.md；CMake 静态编译该目录四个 C 文件 | MIT 许可声明及固定来源已保留；安装器 PROJECT_NOTICES.txt 内容对应 miniz LICENSE。保留上游版权与许可，不把其原创版权改记为本项目 |
| SMAA LUT/空间实现与 RCAS | data/effects/AA_NOTICES.txt；算法来源报告 | 声明为 MIT/宽松许可，与 GPLv2 可组合；安装器资源218含 AA_NOTICES。仍须按原条款保留声明。FXAA 独立实现是项目来源说明的陈述，本轮未执行逐行相似度或专利调查 |
| Windows Media Foundation、Win32/MSVC | CMake 链接 mfplat/mfreadwrite 等及动态CRT，安装器静态CRT | 独立受微软条款约束，不能标为项目 GPL。系统组件与开发工具不因使用而必须打包源码；若今后再分发 redistributable/SDK 文件，另核对准确版本和再分发清单。本轮未做微软合同/SDK完整审计 |
| Ninja/CMake 等构建工具 | tools/dependencies.json 与 shared/assets-manifest.json | 作为独立构建工具使用不等于 Apache/BSD 源码被合入插件；例如 Ninja 的 Apache-2.0 不自动导致产品 GPLv2 冲突。若将工具随产品打包，再单独处理声明 |

关于 Apache-2.0：ASF 明确其与 GPLv3 兼容，而与 GPLv2 不兼容；这里针对需要组成同一衍生作品的代码组合，不是指同一磁盘、同一 Git 目录或工具调用即自动冲突。

## 2. 模型与研究资产

- 当前 CMake 产品目标、data/安装资源及本地正式源码 ZIP 未发现 MoGe、DINOv2、torch 或权重接入；正常产品 HD-2D 仍是现有程序法线。
- 研究环境现在位于 shared/research/normal-compare/，不应再按旧 work/normal-compare 路径判断。git ls-files shared/ work/ 返回空；.gitignore 已隔离这些本地目录，保留清单等白名单文件供后续纳入。忽略规则不是上传审计证明，也不覆盖手工打包行为。
- 本地 model.pt 的 SHA256 是 79a16621928c2bf0ed04659218c55c01075e950507f40bb3332fb4c873d3e1dc。当前官方 microsoft/moge-2-vits-normal 模型卡明确权重 CC BY-NC-SA 4.0，代码 MIT，DINOv2 模块 Apache-2.0；模型卡还提醒适用的训练数据条款。
- shared/assets-manifest.json 的 MoGe/Depth Anything 项写“See source project license”，不足以区分源码与权重，属于明确的资产台账缺项。本轮记录问题，不代替权利人补发授权、不改写模型许可。
- 离线研究代码/权重的本地存在，不自动把产品 GPLv2 改成其他协议。后续若把 DINOv2 Apache 代码合入 GPLv2-only 组合程序，存在兼容障碍；若独立进程运行，要按通信耦合和分发方式另审，不能把“独立进程”当作当然豁免。
- 当前非商业权重条款不能用于声称插件附带模型仍可无条件商用。旧模型卡曾出现 MIT 元数据，不等于已充分证明历史权重、训练数据与目标用途都获授权；历史授权效力需保留具体模型卡版本及授权证据另审。
- Depth Anything V2 Small 也应在清单单独写明所用权重的准确仓库、revision及许可；不能把较大模型的许可与 Small 混用。其 DINOv2/推理依赖应另审，不能由 Small 权重条款推定整个推理栈可并入 GPLv2。

## 3. 发布资产及对应源码

本地 releases/archive/v3.8.0/release-verified/ 已核对：

- 安装器 SHA256：3ba0403b98bbbca6f647d29c861916a38f295e8194b85012e35b98a48c25480e。
- 源码ZIP SHA256：2c16e284f072b34ce428aeb2d60e5915c2fb4f6f6e18e429d64ec98168e58c68。
- 两者均与 RELEASE_MANIFEST.json 一致；源码 ZIP 共998项，包含 LICENSE、miniz许可及NOTICE、算法来源说明、AA_NOTICES、构建脚本/依赖配置。未发现模型研究目录、权重或原生DLL/EXE/LIB。源码包媒体文件361项，主要为文档截图和夹具。
- 安装器当前 setup.rc.in、setup.cpp 和正式发布清单均记录 LICENSE、PROJECT_NOTICES、AA_NOTICES。对安装器内容的结论基于资源清单和源定义；本轮未重新解析PE每个资源及运行安装器，也未全量反编译DLL。
- GPLv2 仅公开源码仓库地址不足以替代所有二进制分发义务。线上提供安装包时，应使接收者能等效取得与该二进制对应的完整源码及必要构建安装脚本；若选择书面要约路线，须满足第3(b)的期限和对象等条件。本地已有匹配版本源码包是正面证据，但本轮未检查GitHub在线资产可下载性、未做干净环境重建或证明精确二进制可复现，不能宣称完整合规验收通过。
- 当前 package_v380.py 的源文件筛选未覆盖迁移后的研究/发布说明路径，且固定清单仍引用旧算法报告路径。这会使未来源码包中的来源文档链接不完整，需核对筛选规则；它本身不是缺失必要源码的既定结论。依赖的 tools/package_v370.py 已实际确认存在，历史源码包也包含该文件。本轮未修复打包脚本。

## 4. 图片、截图、文档和用户素材

本地 Git 跟踪路径与正式源码包均有361个图片文件。SCREENSHOT_PROVENANCE.json 记录了生成来源、hash、版本及部分 synthetic test material 说明；这些是证据追溯，不必然是截图中全部可见作品的再分发许可。

未在已读来源清单中找到逐图的第三方立绘作者、许可及公开再分发授权映射，因此该部分为待核实，不能据此断言全部图片侵权，也不能依据根 GPL 正文就认定它们都可自由再分发。尤其源码包、公开说明书、宣传截图和证据ZIP应分别审查。用户提供目录仅授权本轮本地挑选和测试，不能外推为授权公开原图、衍生法线、宣传截图或整包样本。产品导入/导出用户素材的功能也不会赋予软件作者再许可素材的权利。

## 5. 维持 GPLv2 时的行动建议

1. 由版权人明确 GPLv2 的版本选择和适用范围；第三方保留原声明，媒体另列范围。先澄清既有意图，不以本审查擅自重许可历史贡献。
2. 补齐第三方组件表：准确版本、来源/commit、许可路径、修改范围、是否链接/嵌入、安装载荷位置。Qt 记录 Core/Gui/Widgets 的 GPLv2 选项；不把所有Qt模块统称GPL2。
3. 补齐研究资产台账，分别记录模型权重、推理代码和依赖，MoGe明确当前NC条款与历史证据待审状态；保持研究资产不被通用源码/证据包自动收集。
4. 逐项确认公开截图/夹具中的素材权利；自有/合成素材建立声明，第三方素材取得相应公开范围许可或在未来公开包使用可授权替代品。保留历史资产，另记录处置建议，不删除改写已发布包。
5. 下次发布前核对当前打包入口的文档筛选路径，检查源码ZIP重建所需文件、完整许可和二进制对应关系。历史包保持原样；如需补证或勘误另发文件。

## 状态与证据

本地文件与资产清单/哈希检查：PASS（仅限所述检查）；上游声明读取：见 sources.json；原创权利归属、全部媒体授权、动态推理隔离的衍生作品认定、历史模型许可及完整法律审计：NOT RUN/待专业核实。没有构建或发布产品，不触发产品测试。

证据目录：archive/versions/v3.8.0/evidence/license-boundary-audit/；local-evidence.json记录资产哈希及ZIP清单，sources.json记录本次下载的官方文本URL、大小和SHA256。

## 官方依据

- GPLv2正文及第3节：`https://www.gnu.org/licenses/old-licenses/gpl-2.0.html`
- ASF兼容性：`https://www.apache.org/licenses/GPL-compatibility.html`
- OBS33.0.1：`https://raw.githubusercontent.com/obsproject/obs-studio/33.0.1/libobs/obs.h`
- Qt6.8 Core/Gui/Widgets模块许可：`https://doc.qt.io/qt-6.8/qtcore-index.html`、`https://doc.qt.io/qt-6.8/qtgui-index.html`、`https://doc.qt.io/qt-6.8/qtwidgets-index.html`；本地6.8.3 headers、sbom/qtbase-6.8.3.spdx及licenses/qt6/LICENSE.GPL2。
- MoGe代码：`https://github.com/microsoft/MoGe/blob/main/LICENSE`
- MoGe权重：`https://huggingface.co/microsoft/moge-2-vits-normal/blob/main/README.md`
- MoGe权重文件元数据：`https://huggingface.co/api/models/microsoft/moge-2-vits-normal/tree/main?recursive=1&expand=1`

本报告用于工程决策与发布前核查，商业发布中存在争议的权属和合同条款建议交由法律专业人士确认。

