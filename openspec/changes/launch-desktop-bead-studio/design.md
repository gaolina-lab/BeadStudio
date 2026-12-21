# Design

## Context

本项目从桌面创作出发。用户的关键动作是点盒、拿豆、找点、落豆、取回和熨烫。面向长期摆放的收藏品，最大的成本是每次移动鼠标的干扰、每次失焦的误操作和作品丢失。第一优先级是用一台普通笔记本断网完成“导入 → 逐颗制作 → 再次打开 → 取件 → 相册 → 桌面摆放”。

本轮没有可复用的拼豆工程。已有第三版微缩写实概念图，用于材质及陈列参考。独立游戏原型和关联工具没有共用运行时的要求。产品暂名 **赛博拼豆**，工程暂名 **BeadStudio**。

## Goals / Non-Goals

| 目标 | 可以观察到的结果 |
|---|---|
| 70% 手工 | 画面大部分空间留给底板。玩家点盒取豆，每次点击一笔，放错可以捡起。没有倒计时、消耗、失败或代拼 |
| 20% 成长 | 只看首次占用累计，永久获得笔身和笔头。换图无需重练。可以始终使用镊子 |
| 10% 收藏 | 相册只浏览，进详情才操作。独立成品可摆在桌面，不修改系统壁纸。没有养成、喂食与打卡 |
| 两端原生交付 | Windows 11 x64 和 macOS 14.4+ 的 Intel 与 Apple 芯片。用户不装开发环境。实际桌面图标可启动、可恢复 |
| 本地、轻、可恢复 | 单用户、单进程、事件驱动。离线启动、照片不出机、停止操作后不维持帧循环、写入失败可恢复 |

**范围外** 包括联机、用户系统、计费、云端抠图、动画桌宠、UGC 市场、自动流水线、全局键盘钩子、悬浮广告、游戏内商店、原生移动端和整机壁纸替换。Steam、独立部件拆组和品牌实物色卡出口保留后续评审，不在首发代码预埋空服务。

## Decisions

### D1. 一套核心，两个小型系统适配层

采用 **C++20 + Qt 6.12.1 Widgets / Gui / Core + CMake + SQLite 3.55.0**。编译期固定工具链与校验和，补丁替换需通过同一测试集。Windows 使用 MSVC，Apple 平台以 Clang 编译，接入原生接口的界面边界用 Objective-C++。SQLite 走随包固定的 C API。参见 [Qt 6.12 平台矩阵](https://doc.qt.io/qt-6.12/supported-platforms.html)、[SQLite 版本记录](https://sqlite.org/changes.html) 与[交付手册](engineering/release.md)。

| 备选 | 有利条件 | 在本项目中的代价和决策 |
|---|---|---|
| Qt Widgets + 局部二维绘制 | 共享绘制、图片、窗口及输入，原生适配范围清楚 | 需要实测透明命中、包体和动态库许可，先以小原型验证 |
| 两端全原生 | 对单一平台的窗口控制直接 | 两套视图及题材功能要逐次对齐，保留为个别窗口的退路 |
| WebView 方案 | 文档式面板迭代快 | 两种系统浏览器的画布与透明命中要独立回归，仍需原生适配。首版不再引入前端运行链 |
| 通用游戏引擎 | 大量动态角色和复杂场景时有优势 | 这个版本绝大部分时间画面静止，核心成本是窗口协作、输入和存档。暂不需要场景编辑器与持续渲染 |

只发布 Qt 必需的动态库、平台插件和 JPEG 插件。运行时不带 Chromium、QtWebEngine、Node、Python、推理模型、Qt Quick 或数据库服务。短音效由 WinMM waveOut 与 macOS AudioToolbox 读取本地 PCM，首个声音才开设备，静音或空闲后释放。若实测缺少必要插件，以干净机测试为准回补。所有预算都是首轮门槛，尚未实测。

### D2. 进程与依赖图

```text
BeadStudio  单一 GUI 进程
├─ 系统入口     desktop icon → SingleInstance → SessionController
├─ 视图         BoardSurface · EdgeDock · PanelHost · ExhibitSurface[]
├─ 应用层       CommandRouter · ImportSession · FinishSession · AlbumService
├─ 纯 C++ 核心  Board · ToolRules · Unlocks · ViewTransform · Quantizer
└─ 本地适配     StoreWorker → SQLite       ImageWorker → QImage
               PlatformWin / PlatformMac → 窗口、快捷入口、声音、文件选择
```

依赖只向内流动。核心层只接受数值、结构体和连续字节，不持有窗口、文件句柄或 SQL。应用层验证命令顺序并生成视图变更，视图不直接更新余额、解锁或写库。系统适配层通过窄接口回调，不把 HWND、NSWindow、文件夹特例放入业务逻辑。没有常驻 HTTP 端口、WebSocket、localhost 页面、独立音频进程或安装后自动运行的服务。

- GUI 主线程接收 Qt 事件、维护当前可见工作区、显示暂定变化和已提交版本。禁止在 paintEvent 内解码照片、扫描相册、写磁盘。
- 一个串行存储工作线程独占写连接。短事务按命令顺序提交，返回确认或失败。长备份与恢复在明确的维护状态执行。读页分页，避免 500 件作品占满内存。
- 一个可延迟创建的图片任务队列，最多一项整图处理。新版本使旧结果失效。优先交互预览，空闲再做缩略图。工作线程只传不可变数组或 QImage，所有 QPixmap 和窗口对象留在 GUI 线程。参见 [Qt 线程与图像绘制](https://doc.qt.io/qt-6/threads-modules.html)。
- 系统唤醒采用每用户锁。Windows 使用以用户标识区分的实例锁及只传“唤醒”的本地消息，Mac 优先用应用重新打开事件。用数据目录锁兜底独立版与后续渠道并发。发现占锁先请求唤醒，无法确认原进程已退出时提示只读恢复，禁止抢锁写入。参考 [QLockFile](https://doc.qt.io/qt-6/qlockfile.html)。

### D3. 工程布局与构建边界

下列是后续要创建的工程布局。仓库只保留一套输入规则、色卡和数据格式。每个目录是职责边界，无需为每个服务构建单独动态库。

```text
BeadStudio/
  CMakeLists.txt · CMakePresets.json · deps.lock
  src/
    core/        grid, command, tools, finish, palette, view_transform
    app/         bootstrap, sessions, editor, import, album
    ui/          board, dock, panels, gallery, overlays, renderer
    infra/       sqlite, migration, thumbnail, local_files, image_decode
    platform/    common/  windows/  macos/
  assets/        palette/ templates/ sprites/ icons/ sfx/ licenses/
  packaging/     windows/ macos/
  tests/         unit/ fixtures/ interaction/ recovery/ performance/
  tools/         生成模板、校验色卡、报告包体，均仅构建时运行
  openspec/      需求、设计、任务及后续变更
```

编译目标最少为 `bead_core` 静态库、`bead_io` 静态库、`BeadStudio` 应用和测试。配置 Release、Debug 与测试预设。拟定构建链见下，当前规格目录还不能编译。

```text
cmake --preset win-release
cmake --build --preset win-release
ctest --preset win-release --output-on-failure
cmake --install build/win-release --config Release --prefix stage/windows

cmake --preset mac-universal
cmake --build --preset mac-universal
ctest --preset mac-universal --output-on-failure
cmake --install build/mac-universal --config Release --prefix stage/macos
```

CMake 最低版本建议 3.28。configure、build、test 预设同名，Release 预设也启用测试。每个预设定义唯一二进制目录、架构、C++ 标准、部署目标和安装规则。Qt 通过本机前缀查找，依赖锁含固定补丁、SHA-256、许可证、各平台 SDK 与生成器。构建机先取受审依赖，再做不依赖外网的编译测试。只签署通过检查的 stage 副本。

### D4. 让桌面真正能继续使用

按可见实体划分小窗口。制作板、停靠栏、当前弹出面板、成品的窗口各自只占必要范围。板表面最大限制为所在屏幕的有效工作区，放大后变更内容投影，不把系统窗口放成数万像素。没有全屏透明遮罩。空白桌面区域由系统自然分发事件。

| 表面 | 有效事件 | 退出路由 |
|---|---|---|
| BoardSurface | 滚轮、按下和释放、局部拖拽、临时键盘焦点 | 失焦取消预览和未提交动作，保留余豆 |
| EdgeDock | 盒内滚动、点按装满、拖抓手、面板切换 | 一次装填只触发一次反馈，收起后仅一个小盒 |
| PanelHost | 单一活动弹层。危险确认时只允许当前对话框处理 | 取消返回原作品、滚动和焦点 |
| ExhibitSurface | 锁定时仅绘制。详情发起摆放时由单独可编辑覆盖层接管 | 确认提交变换，取消复原并恢复鼠标穿透 |

首选无框顶层窗口与透明背景，展示窗口设 `WindowTransparentForInput`。仅设置子控件的鼠标透明无法代替跨进程点击穿透。按平台测试前台切换、不同缩放比例、跨屏、睡眠恢复、Mission Control 和全屏切换。若 Qt 平台行为不满足验收，在原生边界实现单独的非激活展示窗。纯透明的外角不得有大块挡点区域。置顶默认关，不使用私有壁纸宿主。参考 [Qt 透明窗口](https://doc.qt.io/qt-6/qwidget.html#creating-translucent-windows)、[窗口输入标志](https://doc.qt.io/qt-6/qt.html#WindowType-enum) 和 [高分屏坐标](https://doc.qt.io/qt-6/highdpi.html)。

### D5. 状态与命令契约

三个状态轴分别管理。切换一个轴不应该无意修改另两个轴。图纸失焦、切换、收起和休眠都会终止未完成的手势。

| 轴 | 合法状态和转换 |
|---|---|
| 会话 | 首次 → 选图 → 制作 ⇄ 收纳 ⇄ 展览。任一可通过入口唤醒。正常退出需存储排空 |
| 作品 | editing → review → covering → heating → peeling → lifting → finished。review 仅临时。取件前允许放弃熨烫返回编辑。取件后开副本或危险确认重做 |
| 指针 | idle → loading / preview / placing / picking / panning / overview / arranging。互斥，松开、失焦或取消回 idle |

命令的公共字段为 operationId、workId、expectedRevision 和 payload。新建以 requestId 去重。成功回执包含 newRevision、dirtyCells、可更新的累计值与解锁差异。失败以 InvalidTarget、Occupied、Outside、StaleRevision、NoSpace、ReadOnly、Corrupt、UnsupportedVersion 等可本地化原因返回，视图不解析 SQL 错误文本。

| 意图 | 最小输入 | 结果及关键约束 |
|---|---|---|
| CreateWork | 已确认的图纸预览和请求 ID | 目标、色卡、空板一次写入，重复请求返回已有 ID |
| Place / Pick / Undo | 锚格、工具快照、朝向或撤销项 | 核心重算覆盖格和变更，不信任 UI 所报新增计数 |
| ChangeView / Load | 图纸坐标、笔身与余量 | 不修改网格，视图单独防抖，落豆时一并保存 |
| BeginFinish / Heat / Peel / Lift | 实际配色指纹、工序和覆盖差异 | 有效阶段才能推进，最终一件作品一个封存版本 |
| Arrange / Recall | workId、显示器、归一位置、缩放、角度 | 仅写展示参数，缩略图与原格表不变 |
| Duplicate / Reset / Delete | 来源版本、操作 ID，危险动作再带确认时绑定的版本 | 复制新 ID。危险操作先快照，版本变化作废原确认 |
| Export / Restore | 选定路径、快照格式、用户确认 | 导出写临时文件后替换。整库恢复先离线验证并保留旧文件 |

详细规则链接到[制作](specs/bead-crafting/spec.md)、[工具](specs/tools-progression/spec.md)、[持久化](engineering/storage.md)及[导入管线](engineering/image-pipeline.md)。

### D6. 图形、声音与主要内存成本

优先用 QPainter 在有尺寸上限的预乘 alpha 图块上合成，静态贴图来自原创中性材质、法线明暗遮罩和版本色号。初期不用逐颗 3D 模型，也不创建 262,144 个控件。局部绘制不足以满足 VP-04 时，先分析高分屏缓存丢失、裁剪与重绘区域，再决定是否另设 GPU 后端。实现细节及仪式动画见[视觉与交互](engineering/experience.md)。

- 512² 图纸的 target 和 placed 各 256 KiB，credited 是 32 KiB，加起来仅 544 KiB。位图、照片和系统窗口缓冲才是峰值成本。
- 若把 64 逻辑像素一格的整张图展开为 RGBA，单层 32,768² × 4 即 4 GiB，在 2 倍屏上达到 16 GiB。必须只画可见范围，屏幕局部坐标减去视口原点后再交给绘制器。
- 相册只加载当前页及相邻一屏的封面。制作时图块缓存上限 48 MiB，缩略图与摆件共享可回收缓存 24 MiB，撤销差异上限 8 MiB。受系统内存压力时先释放不可见资源，保留真实格数据。

### D7. 数据与发行策略

不部署账号、业务服务器、远程配置、对象存储或推理服务。发行文件可放静态下载站，玩家断网使用。签名、公证与发布由发行环节完成。连接 Steam 时新建独立变更，第一版不安装 SDK、不预留账号字段、不启动本地服务。用户换机通过导出已验证的整库快照转移。所有图纸均可脱离原照片复现。发行步骤见[双平台交付](engineering/release.md)。

## Risks / Trade-offs

| 优先级 | 风险 | 最早验证与退出条件 |
|---|---|---|
| P0 | 透明窗截获其他应用输入 | 先用空白板加一个展品，双端覆盖编辑器拖选、滚动与焦点。任何拦截均不得扩展功能 |
| P0 | 数据被清空或丢失 | 对八颗落豆、备份替换、取件及重做做强杀注入。出现部分提交即阻断 |
| P0 | 图标安装在错误路径 | 直接从空白用户、重定向桌面和卷宗卸载后双击验证，不能只看打包日志 |
| P1 | 导入复杂照片去背景差 | 显式展示前后对比、保留原背景、手修。将大模型作为单独提案 |
| P1 | 写实细节让浅色目标看不清 | 基准壁纸和两端实际屏幕做找点测试，先削弱空柱高光 |
| P1 | 双架构包体和签名带来额外成本 | 最小依赖包先称重，并验证依赖许可。超标要给出分项与修正，不随意取消 Mac 或图标 |
| P2 | 手作前期反复跑色盒 | 实测前 50 格的往返和疲劳感。先调装填速度与首张图纸，保持一次点击只落一笔 |

## Migration Plan

第一次安装创建空库和三个只读模板，首个模板确认后才产生作品。旧捞星游戏与本产品无升级关系，绝不扫描或导入旧存档。后续更新以库版本为界，按[迁移手册](engineering/storage.md)留快照、验证和回退。软件回滚和用户数据恢复分开处理。

## Open Questions

没有阻碍首个技术验证的产品问题。发行主体、包标识、证书、开源或商业许可路径是正式发布前的交付依赖。具体色值、解锁节奏、安装包体积与性能阈值按本文作为首轮预算执行，实机数据不足时不下体验结论。Steam 定价和是否上架保持未决定。
