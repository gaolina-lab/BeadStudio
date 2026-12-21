# 赛博拼豆 · 桌面手作

**Windows 与 Mac 预览版 0.1.10　｜　2026 年 12 月 14 日**

本机安装包为 `release/0.1.10/赛博拼豆-0.1.10-双平台一键安装包.zip`。旧版使用者请先「保存并退出」。解压后只需打开对应平台的安装文件。源码构建参阅[施工记录](施工记录.md#继续构建)。

- Windows 11 x64 运行「赛博拼豆-Windows-一键安装.exe」，点击「一键安装」。当前用户安装完成后自动打开应用。
- macOS 14.4 或更高版本运行「赛博拼豆-Mac-一键安装.pkg」，按系统提示确认，随后从「应用程序」打开。Apple 芯片和 Intel 版合并在同一个安装包中。

本次为内部预览。Windows 安装器未签名。Mac 应用使用临时签名，安装包无 Developer ID 签名，未完成 Apple 公证，系统可能阻止安装。

[第一次拼豆](开始玩.md)　·　[图纸与来源](精选图纸.md)　·　[构建与验证](施工记录.md)

## 0.1.10 熨烫与取件

按住底板上的橙色拉片或文字向右拖动铺纸。按住鼠标来回熨烫，留意进度条和补熨亮圈。受热的圆豆逐渐压平，相邻豆子连接成片。向右揭纸后，按住底部对比按钮即可查看熨烫前的原貌。按「取下作品」保存到相册。

![同一倍率的熨烫前后实测](assets/preview/finish-compare.png)

## 0.1.9 相册悬浮删除

把鼠标移到作品卡片上，点击缩略图左下角的「删除」。制作中和已完成的作品都可使用。确认前可按 Esc 取消。删除前自动备份，累计格数和已解锁工具保留。

![作品卡片悬浮操作](assets/preview/35-album-hover.png)

## 0.1.8 取豆和置顶

镊尖和夹住的豆子一直跟随鼠标移动。提示圈标记当前格，点击落豆才对齐格心。点一次豆盒，镊子夹一颗，拼豆笔直接装满。笔头仍决定一笔放几颗。

豆盒栏的图钉在相册和设置之间。点亮后底板和豆盒同时置顶，仍可拖动和调整大小。再点一次取消。图钉与「偏好设置 → 制作区置顶」同步，重启后保留选择。

## 0.1.7 拼豆笔

拼豆笔的笔尖固定朝左上，移到板边时笔尾随边界裁切。按 R 仍可切换多连笔落豆方向。

## 0.1.6 桌面交互

桌面只保留底板、贴边的豆盒栏和自己摆出的作品。板栏之外可以直接操作其他应用。拖外沿移动底板，拖四角调尺寸，双击角标恢复自动大小。滚轮连续缩放图案，外框保持原位。按住空格看全图，松开返回细节。点击三点抓手收纳，拖动抓手切换停靠边。

![桌面制作区，来自 1672 × 941 的控件测试](assets/preview/25-desktop.png)

点「＋」打开新建页。「试拼草莓牛奶」会另存一件示例作品。「姜饼人示例」使用程序绘制的原稿，经过与导入图片相同的处理流程。拖动中线看两侧，按住「看原图」或关闭「左右对比」看完整结果。支持本机选图、拖入图片和粘贴截图。

![导图对照](assets/preview/26-example.png)

默认「自动」根据内容选择「插画优化」或「原图配色」。照片可手动指定「原图配色」。旧存档的格表与色卡保持不变。若想对比外部作者的作品，打开本机 `release/0.1.5/人物转换实测/index.html`。页面包含人物、卡通、动物及实拍共九张，来源、用量和格表分开保留。

## 0.1.4 引入的图库

新建页保留十幅「名画精选」和十张「像素小品」。0.1.5 从实际格表绘制封面，悬停看成品。

![新建页](assets/preview/01-choose.png)

## 0.1.3 已有能力

- **自适应底板。** 拖四角改变宽高，双击角标恢复自动。手调尺寸随作品保存。滚轮只缩放图案。
- **蓝圈找同色。** 蓝白圈和十字标出剩余同色空位，按 N 定位下一处。镊尖直接对准落点，带短暂待机和取放动作。
- **按图取色。** 默认从图片提取代表色，减少杂点并改善暗部层次。仍可切换固定色卡。
- **十款新图纸。** 从海景、邮票、山水、烘焙和蝴蝶等题材开始。[图纸与选题依据](精选图纸.md)

![像素小品](assets/preview/01-pixels.png)

## 0.1.2 已有能力

- **用自己的图片。** 点击、拖入图片或粘贴截图，在本机选轻松拼、均衡或精细。预览可放大，裁剪和手修在切档时保留。
- **底板保持原位。** 对准要拼的地方滚动缩放，中键拖动图案，按住空格回看全图，放开回到刚刚的位置。
- **立体收藏盒。** 新建、预览、工具、设置、相册统一换装。豆子落下时轻微回弹，只有取件保存成功时庆祝。

![名画精选的色块模式](assets/preview/01-grids.png)

[0.1.2 变更规格](openspec/changes/upgrade-desktop-bead-studio-012/specs/studio-refresh/spec.md) · [技术方案](openspec/changes/upgrade-desktop-bead-studio-012/design.md)

玩家双击桌面的小花图标，选一张图纸或导入自己的照片，在彩色底板上一颗颗放豆。随时可以收起，隔天回到原来的那一格。拼完后亲手覆纸、熨烫、揭纸、取件，成品可摆在桌面，下一幅可以接着做。

下文是 OpenSpec 正式发行目标，预览版实际范围以[施工记录](施工记录.md)为准。当前视觉基准见[桌面制作区实测](assets/preview/25-desktop.png)。系统桌面背景保持原样。

## 一页看懂首发

| 问题 | 本期方案 |
|---|---|
| 用什么开发 | C++20、Qt 6.12.1 Widgets、局部二维绘制、SQLite 和 CMake。共用业务和渲染，只在窗口行为、图标、安装和音频处适配系统 |
| 一键怎么做 | Windows 当前用户签名安装器，一次明确的“安装并打开”，自动建立真实桌面快捷方式。Mac 提供签名公证的通用应用，拖入应用程序后首次启动引导创建 Finder 桌面替身。其后均双击小图标打开 |
| 需要服务器吗 | 日常使用不需要。图纸、色卡、计算与存档全部随包或本地提供。发布方需要文件分发渠道以及签名、公证所需网络。无用户账号、默认遥测和后台更新服务 |
| 是否先上 Steam | 先交付两端可独立运行的版本，Steam 留作第二阶段分发选择。发行包可以离线交给用户。首发不做支付、联机或云存档 |
| 作品归谁管 | 原照片不上传，生成的目标、色卡、进度、摆件位置保存在当前账户。可导出单件透明 PNG，或导出整库到另一台电脑恢复 |
| 怎样避免吃性能 | 无全屏透明帧循环。屏幕只画可见区域，静置停止绘制，导图按需开一个后台任务，处理后释放大图。包体、CPU、内存有独立验收指标 |
| 第一步该做什么 | 用一块板、一件雏菊摆件、一条工具栏，在两端实测不挡点击、四边停靠、跨屏命中、桌面图标重启和空闲占用。通过后再扩大功能 |

## 已确认与工程默认

| 类别 | 内容 |
|---|---|
| 已确认 · 体验 | 70% 手作、20% 永久工具成长、10% 收藏。优先自由创作，动画桌宠延后。微缩写实材质、矩形或方形实体底板、始终有目标色，取件后只保留独立异形作品 |
| 已确认 · 输入 | 点盒取豆、单击放置、可以取回。拼豆笔点一次色盒装满。滚轮看整幅到细节，工具栏吸附四边。无分支、辅助路线与强制升级 |
| 已确认 · 保护 | 相册最大化展示所有作品，进详情才自定义。整图重做没有任何快捷入口，必须二次确认。作品可边摆边做，退出后桌面恢复 |
| 工程默认 · 可试调 | 先支持 Windows 11 x64、macOS 14.4+ 双架构。64 色自有色卡，图纸默认长边 64 格、最多 512 格。边缘连通去背景加手工修补。复杂照片不承诺一键完美抠图 |
| 工程默认 · 可试调 | 首次占用累计永久解锁。镊子单夹，笔身一次装满，50 格开启首支笔。不同色能放，漏格不能取件。多颗笔头遇占用、镂空或越界整笔不放 |
| 工程默认 · 简化 | 独立部件先整组保留相对位置，暂不提供拆组。先交付三个模板、透明 PNG 和整库备份，暂缓品牌色卡、分色打印图纸、云同步、账号和自动更新 |

用户未明确的数字和实现方式以本版默认值启动验证。后续若调整，先修改对应的需求、测试和任务，避免多份文档相互冲突。视觉参考不能覆盖格子和计数规则。

## 工程阅读顺序

1. 产品与负责人先读[立项范围](openspec/changes/launch-desktop-bead-studio/proposal.md)和[总体设计](openspec/changes/launch-desktop-bead-studio/design.md)，确认首发边界与发布成本。
2. 开发和测试按下表找到相关能力。需求用 MUST 表示硬性条件，每个 WHEN / THEN 对应一次可以验证的行为。
3. 按[施工清单](openspec/changes/launch-desktop-bead-studio/tasks.md)分配任务，按照[验收手册](openspec/changes/launch-desktop-bead-studio/engineering/verification.md)提交证据。没有对应证据不得标记完成。

| 能力 | 使用者关心的结果 |
|---|---|
| [DS · 桌面工作区](openspec/changes/launch-desktop-bead-studio/specs/desktop-shell/spec.md) | 只占用板和栏，可收起、可找回、不挡其他应用 |
| [PI · 导入与图纸](openspec/changes/launch-desktop-bead-studio/specs/pattern-import/spec.md) | [图像算法与 64 色快照](openspec/changes/launch-desktop-bead-studio/engineering/image-pipeline.md)，从照片到图纸可预览和修正 |
| [BC · 制作与缩放](openspec/changes/launch-desktop-bead-studio/specs/bead-crafting/spec.md) | 大图、逐格取放、撤销、快捷键和跨屏 |
| [TP · 工具成长](openspec/changes/launch-desktop-bead-studio/specs/tools-progression/spec.md) | 笔容量、旋转笔头、装填、解锁阈值与防重复 |
| [FN · 熨烫取件](openspec/changes/launch-desktop-bead-studio/specs/finishing/spec.md) | 保留自定义配色，手动定型，中断可继续 |
| [AD · 相册展览](openspec/changes/launch-desktop-bead-studio/specs/album-display/spec.md) | 浏览、详情、摆放、锁定、导出和重做保护 |
| [LL · 本地作品库](openspec/changes/launch-desktop-bead-studio/specs/local-library/spec.md) | [数据字典、事务和恢复](openspec/changes/launch-desktop-bead-studio/engineering/storage.md) |
| [VP · 视觉与性能](openspec/changes/launch-desktop-bead-studio/specs/visual-performance/spec.md) | [交互参数、材质和声音手册](openspec/changes/launch-desktop-bead-studio/engineering/experience.md) |
| [DL · 双端交付](openspec/changes/launch-desktop-bead-studio/specs/delivery/spec.md) | [安装、图标、签名、公证、更新与 Steam 后续方案](openspec/changes/launch-desktop-bead-studio/engineering/release.md) |

## 分期和工作量

以下是排期假设，供一名熟悉跨平台 C++ 的开发者与按需支持的美术、测试人员拆分工作。包含常规返工，不含证书申请等待、外部审核或商店运营。实际以阶段 A 的数据修正。

| 阶段 | 任务组 | 参考人日 | 可验收交付 |
|---|---|---:|---|
| A · 消除系统风险 | 1 | 4–7 | 两端最小样包，真实桌面图标、透明穿透、空闲占用及多屏记录 |
| B · 首张可玩的图 | 2、3 | 10–15 | 离线拼第一幅、恢复、纠错、满板缩放与临时全景 |
| C · 自己的照片和工具 | 4、5 | 10–16 | 装笔、成长、预览、去底与色卡一致性 |
| D · 做完并留下 | 6 | 8–13 | 熨烫、相册、成品摆放与导出，重做前有保护快照 |
| E · 保护和发版 | 7、8 | 10–16 | 故障恢复、原生架构实测、签名交付、全链路回归 |
| 合计 | 8 组 | 42–67 | 人日是工作量估计，不等于日历承诺 |

**资源优先级。** 先保证动作命中、桌面入口和作品安全，再提高材质精度。空闲 CPU 目标不超过单核 0.5%，收纳内存目标不超过 90 MiB。性能紧张先降不可见缓存和非关键动画，不削减 512² 正确性、存档保护或任何一个平台。发行前准备真实 Windows、Intel Mac 与 Apple 芯片 Mac、对应签名身份、图标源文件及许可记录。未确定商店定价不影响本地开发。

## OpenSpec 使用

在本目录执行。OpenSpec 工具只供项目人员使用，玩家不用安装。以下示例采用创建时验证的 CLI 版本。

```text
pnpm dlx @fission-ai/openspec@2.4.0 status --change launch-desktop-bead-studio
pnpm dlx @fission-ai/openspec@2.4.0 validate launch-desktop-bead-studio --type change --strict --no-interactive
pnpm dlx @fission-ai/openspec@2.4.0 instructions apply --change launch-desktop-bead-studio
```

当前处于新变更阶段，规范位于 `openspec/changes/launch-desktop-bead-studio/specs/`。根 `openspec/specs/` 留给落地后归档生成的正式基线，避免把设计方案标成已发布能力。此时不要执行归档。维护流程参考 [OpenSpec 官方 CLI 说明](https://github.com/Fission-AI/OpenSpec/blob/main/docs/cli.md)。
