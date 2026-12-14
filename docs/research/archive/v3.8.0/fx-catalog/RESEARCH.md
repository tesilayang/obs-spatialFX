# v3.8.0 渲染可行性研究

日期：2026-12-08。本文保留方案阶段的技术研究和建议预算，文内 NOT RUN 为研究时状态。实现和最终实测结果见 IMPLEMENTATION.md、TEST_REPORT.md；三维短样本见 PARTICLE_3D_RESEARCH.md。

已阅读 `DEVELOPMENT_STANDARDS.md` 与 `docs/architecture/SPATIAL_COORDINATE_CONTRACT.md`。目标为 OBS 33.0.1、Windows x64、C++17、D3D11；继续以 `evaluateSceneAt()` 发布的 `surfaces` 为几何权威，渲染线程不等待 UI、不读盘、不逐帧创建纹理。

最新反馈：法线只做自动生成；拖帧修订为“思安威斯坦式”可调色多重残像，撤销间歇停帧；删除雨窗水滴，FX收整为10类。最终范围与资源门槛以 `UPGRADE_PLAN.md` 第二稿为准。第6节全帧率延迟环只作为未采用方案的成本对照，多重残像使用有限、稀疏采样的历史快照。

## 1. 建议范围

| 能力 | v3.8.0 建议 | 明确边界 |
|---|---|---|
| 二维图层法线受光 | Alpha轮廓与亮度高度场自动生成，逐实例启用 | 改变局部受光，不增加几何厚度、轮廓或自阴影 |
| 椭圆聚光 | 世界空间光轴、横纵外半角、内圈比例及滚转 | 光斑与可见光束分别控制；不承诺照片级物理光度 |
| 可见光束 | 有界锥体代理几何或少量切片，软边及深度约束 | 明示为近似散射；有透明交叉和视角局限 |
| 粒子 | 可重放的解析轨迹、批量光栅绘制，先支持图层前后 | 先做 2.5D；完整三维遮挡与透明排序另设原型门槛 |
| 多重残像 | 有限历史图像及世界位姿，多层染色、逐层色移和衰减 | 主体实时；不采用全帧率长延迟缓存，不以单帧平移替代历史姿态 |

官方依据：OBS 33.0.1 公共图形 API 提供纹理、顶点/索引缓冲、混合状态和计时查询；公开 shader 类型为 vertex/pixel，公开接口未提供完整 compute dispatch 或 instanced draw。D3D11 本身支持更丰富的 GPU 技术，不代表 OBS 的 `gs_*` 已暴露这些能力。首版以现有抽象可实现的缓存 VB/IB 批量绘制为基线，直接接入原生设备需独立证明状态恢复及生命周期安全。[OBS 固定版本源码](https://raw.githubusercontent.com/obsproject/obs-studio/33.0.1/libobs/graphics/graphics.h)、[OBS 图形 API](https://docs.obsproject.com/reference-libobs-graphics-graphics)。

## 2. 法线图：最终表面上的 TBN

切线空间法线随表面方向变换，而不是固定在世界坐标；法线图只改变光照计算，不能让平面产生真实凹凸轮廓。Unity 官方文档明确区分这些能力。[Unity 法线图说明](https://docs.unity3d.com/6000.0/Documentation/Manual/StandardShaderMaterialParameterNormalMap.html)。

本项目建议：

1. 本版不提供法线文件导入。自动高度场由平滑亮度和Alpha轮廓构成，GPU预处理生成单位法线；法线纹理作为数值采样，不执行颜色的sRGB解码。已有底色中的明暗不能唯一决定真实表面，只作为近似高度细节。[Unity 禁用 sRGB 采样](https://docs.unity3d.com/6000.0/Documentation/Manual/disable-srgb-sampling-textures.html)
2. T、B 来自最终表面上内容 U、V 增加的方向，考虑最终角点、UV、裁切与镜像。当前纯刚性平面下可写为 `T=sign(scaleX)*right`、`B=sign(scaleY)*down`、`N=normal`；`N` 保留项目既定受光面语义。禁止直接用 `cross(T,B)` 替换 N，否则单轴镜像会翻转受光面。Unity 官方变换代码同样保留切线手性与奇数次负缩放符号。[Unity SpaceTransforms.hlsl](https://github.com/Unity-Technologies/Graphics/blob/master/Packages/com.unity.render-pipelines.core/ShaderLibrary/SpaceTransforms.hlsl)
3. 世界法线为 `normalize(T*n.x+B*n.y+N*n.z)`；非均匀缩放时保持正交基，不能直接把带长度的 `plane_right/down` 当单位切线。若将来允许剪切或一般三维变形，再引入完整逆转置及切线正交化；当前装配契约禁止剪切近似。
4. 插片装配、锚点修正、几何 FX 和 billboard 求解全部完成后才读 TBN；禁止按作者欧拉角另建基。法线与底色必须经过同一最终 UV 映射。零缩放、非法 UV 或资源失效回退平面法线；缺资源要显示状态。
5. 法线图只影响直接光和约定的高光；阴影投射仍读取原始几何及素材 Alpha。透明像素不可因法线增加 Alpha；继续保持项目预乘颜色与附加灯光通道的合成约定。

专项图案建议用平坦蓝图、左右斜坡和上下斜坡；覆盖单轴镜像、双轴镜像、非均匀缩放、裁切、插片、billboard、相机绕背和接边面。平坦图必须与关闭法线图结果一致。以上属于方案验证要求，未执行。

## 3. 椭圆聚光与可见光束

标准聚光使用方向、角度和距离衰减；内角描述全强度区域，外角描述影响边界。Unity 有独立的 `innerSpotAngle`；Godot 的 SpotLight3D 用角度、角度衰减与范围描述锥形光。[Unity 内角 API](https://docs.unity3d.com/6000.0/Documentation/ScriptReference/Light-innerSpotAngle.html)、[Godot SpotLight3D](https://docs.godotengine.org/en/stable/classes/class_spotlight3d.html)。椭圆扩展是本项目设计，不是直接调用 OBS 内置灯光。

建议以最终世界灯位 L 和正交基 `(U,V,D)` 定义聚光。D 指向照射方向，U/V 体现滚转；对表面点 P：

```text
q = P - L;  z = dot(q,D)
rho = length((dot(q,U)/(z*tan(thetaX)), dot(q,V)/(z*tan(thetaY))))
cone = z>0 ? 1-smoothstep(innerRatio,1,rho) : 0
```

`thetaX/thetaY` 为外半角，必须严格小于 90°；两个角相等退化为圆锥。内圈是外椭圆的同比缩小，`innerRatio∈[0,1]`；等于 1 时使用硬边分支，避免零宽 smoothstep。继续使用现有欧氏距离范围衰减，再乘 cone；光斑、阴影、光束共享同一最终灯位与光轴。绑定灯只应用一次图层求值变换。

**光束近似：**少量透明切片或锥体代理面能形成可见束状图案，但透明面叠加、摄像机穿入和遮挡交叉可能暴露近似。需要近裁剪、最大长度、软交界、画面覆盖率上限及独立开关。不能仅给一个圆锥外壳加 Alpha 就宣称体积散射。

**真实体积：**本项目至少需要沿视线求光束体积的进入/退出区间，积分密度、透射和单次散射，再考虑阴影；与透明图层的正确交叉还需要额外透射信息，单份最近深度不足。Godot 的实现使用三维视锥网格（froxel），有体积尺寸、深度和时间重投影等质量参数；官方明确其采用单次散射，时间重投影可能使移动灯光或雾体产生拖影。因此建议后续用降分辨率、有界单次散射原型评估，首版不预设为免费能力。[Godot 体积雾技术及限制](https://docs.godotengine.org/en/stable/tutorials/3d/volumetric_fog.html)

## 4. 解析粒子与真正三维粒子

**低 CPU、可定位播放头的方案：**实例种子、粒子索引和出生序号决定随机值；以绝对时间计算年龄、出生/死亡和解析轨迹，例如 `p=p0+v0*a+0.5*g*a²`。固定发射窗口或周期须能直接求出本时刻存活粒子，不从第 0 帧逐步重放。默认使用缓存的静态粒子属性、四顶点和索引批次；顶点 shader 从时间求位置，CPU 每帧仅更新少量参数。动态编辑时重建，关闭时停止发射与绘制。此为项目建议；GPU 浮点不能承诺跨 GPU 像素级一致，确定性验收应分同环境回放与跨环境误差容限。

| 模式 | 能力及限制 | 推荐验收 |
|---|---|---|
| 2.5D | 屏幕或图层局部发射，可指定在选定图层前/后；粒子可有 Z，但不保证与所有面逐像素正确交叉 | 拖动、倒放定位、镜头运动和插片运动后保持绑定；层级关系稳定 |
| 有界 3D | 世界 XYZ 发射体积、相机朝向粒子片、近裁剪及几何深度测试 | 旋转相机穿越粒子体积；粒子与倾斜层交叉；半透明素材和多发射器互穿 |

真正三维位置不自动等于正确透明合成：常规 Alpha 混合依赖绘制顺序；只按图层中心或单个发射器中心排序会在相交处出错。逐粒子排序提高 CPU/上传成本；GPU 排序或顺序无关透明需要额外缓冲与通道。加法混合能降低顺序敏感性，但不适合所有烟雾和雪花，也不解决与透明图层的全部遮挡。Godot 同样区分按索引、寿命和视深度排序，并提醒透明排序存在边界。[Godot GPUParticles3D](https://docs.godotengine.org/en/stable/classes/class_gpuparticles3d.html)、[Godot 材质透明排序](https://docs.godotengine.org/en/stable/tutorials/3d/standard_material_3d.html#transparency)。

主要成本是粒子覆盖面积 × 重叠次数，而非粒子数量一个指标；全屏雾片可能比很多小火星昂贵。应限制活跃粒子、发射器、屏幕片尺寸和批次数，复用图集与状态，离屏/失活时裁剪；每层整屏中间纹理会再增加填充和显存。Godot 的官方 GPU 优化说明透明过度绘制、全屏效果和像素填充成本。[Godot GPU 优化](https://docs.godotengine.org/en/stable/tutorials/performance/gpu_optimization.html)

## 5. 建议基准门槛（全部 NOT RUN）

先固定实际测试硬件、驱动、OBS33.0.1、1920×1080/60fps、相同素材与编码配置。三维粒子的决策测试采用 `UPGRADE_PLAN.md` 指定的128/512粒子，预热10秒、记录120秒、交替至少3轮。阶段通过后，最终组合可增加10分钟观察，但不增加无关功能全量回归。基准场景建议8个图层、1盏灯；压力档32层/4灯，另加少量大透明片，用实际屏幕覆盖率说明负载。光束测1/4盏和近距离满屏情况；法线测512²/2048²资源与镜像、动态绑定组合。

- 三维粒子保留门槛采用主方案的平均新增≤0.5ms、p95新增≤1ms和无持续丢帧；此处不另设更宽松的第二套门槛。其他模块分项报告实际资源增量，不提前承诺零成本。
- 60fps 的理论帧预算为 16.667ms。记录整帧渲染耗时、插件 CPU/GPU 分段、p95/p99、OBS 渲染延迟帧和编码延迟帧及变化；基线已经过载时先标明，不把负增量掩盖成通过。
- GPU 时间用异步查询获取；查询不可用时标明 BLOCKED，禁止把 CPU 提交时间替代 GPU 时间，也禁止渲染线程忙等。OBS 公共 API 有 `gs_timer_*`；原生 D3D11 时间戳需要检查 disjoint，有效结果应延后读取，`GetData` 未就绪返回 `S_FALSE`。[OBS 固定 API](https://raw.githubusercontent.com/obsproject/obs-studio/33.0.1/libobs/graphics/graphics.h)、[D3D11_QUERY](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/ne-d3d11-d3d11_query)、[GetData](https://learn.microsoft.com/en-us/windows/win32/api/d3d11/nf-d3d11-id3d11devicecontext-getdata)
- 记录专用/共享 GPU 内存与逻辑资源字节、峰值、关闭后平台值；连续开关20次、场景切换及分辨率切换后不得随次数持续增长。只按稳定平台判断缓存回收，不要求驱动内存计数瞬间归零。性能不达标时先降默认容量、束覆盖率或采样档，再决定是否纳入首版。
- 按项目标准只回归本次图形功能及直接受影响的坐标、遮挡、光照、资源生命周期与输出；最终 DLL/着色器哈希绑定真实 OBS 证据。此研究不构成 PASS，也不包含功耗结论。

## 6. 未采用：延迟帧环的理论显存

无压缩、无 mip、无 MSAA 时，逻辑像素存储为 `width*height*bytesPerPixel*N`。RGBA8 每像素4字节，RGBA16F每像素8字节；格式位数依据 Microsoft DXGI 枚举。驱动对齐、资源元数据、源捕获、合成暂存和其他效果纹理另计。[DXGI_FORMAT](https://learn.microsoft.com/en-us/windows/win32/api/dxgiformat/ne-dxgiformat-dxgi_format)

假定 1080p60，完整环同时保留当前帧与最大延迟历史帧，`N=ceil(delaySeconds*60)+1`：

| 最大延迟 | 槽数 N | RGBA8 MiB | RGBA16F MiB |
|---|---:|---:|---:|
| 0.1秒 | 7 | 55.37 | 110.74 |
| 0.5秒 | 31 | 245.21 | 490.43 |
| 1秒 | 61 | 482.52 | 965.04 |
| 2秒 | 121 | 957.13 | 1914.26 |

MiB=2²⁰字节；一张1080p RGBA8为7.91015625MiB，RGBA16F为15.8203125MiB。以上是算术容量，不是显卡实测分配或峰值。4K像素数为1080p的4倍；多个独立实例按各自尺寸和容量累加，不能忽略倍数。

本版不实现上述全帧率长延迟环。多重残像按指定间隔保留有限历史快照，同时记录各自位姿；对不同目标按实例分别管理，不能错误共享。960×540 RGBA16F每张约3.96MiB，8张约31.64MiB；1920×1080的8张约126.56MiB，均只计算图像本体。默认半分辨率旧残像不改变当前主体的画质。

## 7. 多重残像的技术路线

Adobe的Echo把多个时刻的帧组合，并提供Echo Time、Number of Echoes、Starting Intensity、Decay和Echo Operator。这可以借鉴为时间间隔、残像数量、起始强度、衰减及混合模式的参数组织；OBS实时源无法读取未来帧，本版仅积累已经到达的历史样本。[Adobe After Effects时间效果：Echo](https://helpx.adobe.com/after-effects/using/time-effects.html)。

本项目在此基础上还要保存图层历史世界位姿与UV，才能表现时间轴上的空间运动轨迹；给历史图像按年龄染色并用统一色带控制色移。当前主体继续实时绘制。原始视频中已经发生的肢体姿态变化必须来自过去图像，不能只复制当前帧并平移。

首选有界快照环，样本包含时间戳、像素、Alpha、裁切与最终位姿。取样位于残像合成之前，避免递归反馈；普通反馈拖尾仍是同入口的另一模式。历史只存运行时内存，工程存配置，重新载入后重新暖机。另需测试多个对象、动态源、图层动画、透明边、遮挡、镜头变化和预算越界，当前均NOT RUN。
