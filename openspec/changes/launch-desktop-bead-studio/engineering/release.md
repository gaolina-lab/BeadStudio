# 赛博拼豆的双平台交付方案

适用范围为首个独立发行版。对应 [delivery](../specs/delivery/spec.md)、[desktop-shell](../specs/desktop-shell/spec.md) 和 [local-library](../specs/local-library/spec.md)。下文是施工要求，安装文件、签名、公证与实机验收均待实施。

## 1. 玩家拿到什么

| 渠道 | 玩家收到的文件 | 第一次使用 | 此后入口 |
| --- | --- | --- | --- |
| Windows 11 x64 独立版 | `BeadStudio-{版本}-win-x64-setup.exe` | 打开签名安装器，确认一次“安装并打开”。默认安装到当前用户目录并创建桌面图标 | 双击桌面上的“赛博拼豆”快捷方式 |
| macOS 14.4 及以上独立版 | `BeadStudio-{版本}-mac-universal.dmg` | 打开磁盘镜像，将“赛博拼豆”拖到“应用程序”，首次打开时选择“创建桌面图标并开始” | 双击桌面上的“赛博拼豆”替身，退出磁盘镜像后仍可打开 |
| Windows 免安装包，候选 | `BeadStudio-{版本}-win-x64.zip` | 整个目录解压到稳定位置，双击 `BeadStudio.exe`，从设置创建桌面快捷方式 | 与安装版共用作品库，移动程序后可修复入口 |

**交付优先级**。两个独立版均为发布条件。免安装压缩包可以稍后提供。玩家无需自行安装 Qt、编译器、数据库、浏览器内核、Python 或 Node.js。系统签名、权限和首次打开确认必须保留。“一键”指准备好程序后从桌面直接打开，不能保证所有系统策略下都免确认。

**首次打开**。图标启动后直接显示可开始制作的模板和本机导图入口。已有作品时恢复上次环境。收到第二次启动请求后唤醒已有实例，若只显示收起的工具盒则将其展开到可见工作区。恢复失败时优先给出本机修复、备份和打开相册的入口。不得只在系统托盘运行而让玩家看不到应用。

**断网也能开始**。模板、色卡、图标、音效、图形、抠图算法和依赖都在包内。运行时没有账号、许可证服务器、远端抠图、后台更新服务或默认遥测。独立包可从静态下载页或离线介质交付。发布方签名时间戳、Apple 公证和未来的商店上传可使用网络，与玩家运行时分离。离线测试必须区分应用本身发起的连接和操作系统的证书检查。

## 2. 版本和目录契约

| 工程项 | 初始选择 | 施工要求 |
| --- | --- | --- |
| 用户可见名称 | 赛博拼豆 | 应用、卸载条目、桌面入口和帮助统一命名。工程名固定为 `BeadStudio` |
| 公共构建 | C++20、CMake、Qt 6.12.1 动态库、SQLite C API | 两端使用相同 Qt 补丁和 SQLite 版本。固定编译器、SDK、资源版本、校验和及依赖来源。发布前复核支持矩阵与修复公告 |
| Windows | Windows 11 x64，Visual Studio 2022 的 MSVC v143、Windows SDK、NSIS 3 Unicode | 原生 x64。Windows ARM64、Windows 10 不在首发承诺内 |
| Mac | macOS 14.4 起，Xcode 16 或更高，macOS 15 SDK 或更高 | Universal 2 同包提供 arm64 与 x86_64。第一阶段就要有 Intel 与 Apple 芯片的测试设备 |
| 稳定身份 | Windows 安装键、应用标识、macOS Bundle ID、发布主体 | 首个候选版前使用发行方拥有的反向域名并冻结。禁止把渠道名、包版本或用户显示名写入作品库路径 |

Qt 6.12.1 有公开源码包。Qt 6.8 能覆盖更早的 Mac，但不以能无条件取得其后续商业 LTS 补丁为前提。依据 [Qt 6.12.1 发布记录](https://www.qt.io/blog/qt-6.12.1-released)、[支持平台矩阵](https://doc.qt.io/qt-6.12/supported-platforms.html) 和 [Qt 维护周期](https://doc.qt.io/qt-6/qt-releases.html)。若未来补丁提高最低系统版本，先复测，再明确调整支持范围。

| 用途 | Windows | macOS |
| --- | --- | --- |
| 主程序 | `%LOCALAPPDATA%\Programs\BeadStudio\BeadStudio.exe` | `/Applications/赛博拼豆.app`，无系统目录写权限时支持 `~/Applications/赛博拼豆.app` |
| 当前用户作品库 | `%LOCALAPPDATA%\BeadStudio\studio.sqlite` | `~/Library/Application Support/BeadStudio/studio.sqlite` |
| 桌面入口 | 当前用户 Desktop 已知文件夹中的 `赛博拼豆.lnk` | 当前用户 Desktop 目录中的 Finder 替身“赛博拼豆” |

路径显示为约定示意，实际通过平台 API 定位。Windows 处理 OneDrive 重定向，Mac 处理 iCloud 桌面与授权状态。程序目录只放发行文件。作品库及其附属文件、迁移备份、个人偏好均留在用户目录。换发行渠道仍以当前操作系统用户作为隔离边界，不自动同步两台电脑上的作品。

## 3. Windows 施工顺序

1. **组装发布目录**。Release x64 完成 `cmake --install` 暂存后，对主程序运行同版 `windeployqt`，使用 `--release --no-compiler-runtime` 独立管理运行库。检查 `Qt6Core.dll`、`Qt6Gui.dll`、`Qt6Widgets.dll`、`platforms/qwindows.dll`、`imageformats/qjpeg.dll` 和实测必需的依赖。PNG、JPEG 的实际读写用例必须通过。SQLite 随主程序构建，音效通过系统 waveOut。移除开发工具、调试符号、示例、未用插件及 QML/WebEngine。保存依赖扫描清单，依照 [Qt Windows 部署说明](https://doc.qt.io/qt-6.12/windows-deployment.html) 校验目录。
2. **解决干净机器运行问题**。获得适用再分发权后，从对应 Visual Studio 的官方 Redist 目录取 REDIST 清单允许的 x64 CRT 文件与程序并排交付。该方式适合无管理员权限场景，需要在运行库更新时重发。禁止从系统目录、编译器工具目录或调试目录抓取 DLL。若许可或维护条件不满足，暂停该包的公开发布，重新选型并复测 DL-01。不得让玩家手动下载补丁或强制管理员提权。参考 [微软再分发许可范围](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files?view=msvc-170) 及 [运行库部署方式](https://learn.microsoft.com/en-us/cpp/windows/choosing-a-deployment-method?view=msvc-170)。
3. **生成单个安装文件**。NSIS 使用 `RequestExecutionLevel user` 和 `SetShellVarContext current`。只写当前用户程序目录、开始菜单、桌面快捷方式及 HKCU 卸载项。单页显示安装位置、桌面图标默认开启和“安装并打开”。先在同卷暂存并验证文件，再切换到稳定路径。安装取消、磁盘不足或旧程序拒绝退出时保留原版。参照 [NSIS 安装脚本规范](https://nsis.sourceforge.io/Docs/Chapter4.html)。
4. **创建桌面图标**。安装器和“设置 → 恢复桌面图标”共用同一识别规则。解析 `FOLDERID_Desktop`，通过 Shell Link 写入程序绝对路径、工作目录、图标资源和应用标识。保存后重新解析确认目标存在，避免指向安装器、临时目录或旧版本。若同名文件属于用户，保留原文件并用无冲突名称。已存在同目标入口时不再创建。参考 [Microsoft Known Folders](https://learn.microsoft.com/en-us/windows/win32/shell/known-folders) 和 [Shell Links](https://learn.microsoft.com/en-us/windows/win32/shell/links)。
5. **签名与验证**。正式构建用受保护的代码签名身份，先签自有可执行文件和卸载程序，再签最终安装器。用 Windows SDK SignTool 指定 SHA-256 文件摘要和带 SHA-256 摘要的 RFC 3161 时间戳。验证 `signtool verify /pa /v` 退出状态、发布者、时间戳和证书链。第三方原签名保持不变。签名无法保证每台机器都没有系统提示，禁止通过关掉系统检查来通过验收。参照 [SignTool](https://learn.microsoft.com/en-us/windows/win32/seccrypto/signtool)。

## 4. Mac 施工顺序

1. **组装单个应用包**。在 Mac 构建机设置 `CMAKE_OSX_DEPLOYMENT_TARGET=14.4`，`CMAKE_OSX_ARCHITECTURES` 同时含 arm64、x86_64。生成带独立图标、稳定 Bundle ID 和版本号的应用，使用 `macdeployqt` 放入 Qt frameworks、Cocoa 平台插件、JPEG 插件等运行时依赖。SQLite 和系统 AudioToolbox 都按双架构编译链接。用 `lipo -archs` 检查主程序与每个嵌入的 Mach-O 文件，用 `otool -L` 排查指向开发机的绝对依赖。任一所需插件缺少切片都阻断通用包发布。依照 [Qt macOS 构建说明](https://doc.qt.io/qt-6.12/macos.html) 和 [Qt macOS 部署说明](https://doc.qt.io/qt-6/macos-deployment.html)。
2. **应用签名**。使用发行方的 Developer ID Application 证书。从最内层动态库、插件、框架依次签到外层应用，启用 Hardened Runtime 和安全时间戳，只申请必要权限。禁止使用 `--deep` 替代逐层签名。用 `codesign --verify --deep --strict --verbose=2` 做递归验证。[Apple 分发签名说明](https://developer.apple.com/documentation/xcode/creating-distribution-signed-code-for-the-mac/)
3. **独立公证应用和磁盘镜像**。压缩已签名应用，使用 `xcrun notarytool submit` 提交并等待 Accepted，保留提交 ID 和日志。给原始应用执行 `xcrun stapler staple` 及 `validate`，随后制作包含应用和 Applications 快捷入口的只读 DMG。签名并公证最终 DMG，再对镜像附票及验证。先公证应用便于复用同一已验签应用做其他渠道交付。最终在干净机器上保留正常下载来源标记做一次在线、一次离线启动。参考 [Apple 公证流程](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution) 和 [磁盘镜像及附票](https://developer.apple.com/documentation/xcode/packaging-mac-software-for-distribution)。
4. **固定应用位置**。若玩家直接从 DMG、临时目录或系统随机化路径运行，允许查看引导，提示拖入“应用程序”并从新位置打开。不要创建指向挂载卷、临时目录或旧安装副本的替身。用户已将应用放在自有稳定目录时，用实际 Bundle URL。
5. **生成真正的桌面替身**。首次启动明确显示“创建桌面图标并开始”和“稍后”。选择创建后，Objective-C++ 适配层以应用的 Bundle URL 生成 `suitableForBookmarkFile` 数据，调用 Foundation 的 `writeBookmarkData` 写出 Finder alias。先在桌面内部创建唯一临时文件，再以不覆盖的方式改名。解析并校验其目标 Bundle ID、路径和图标，遇到同名文件保留原文件。Apple 的写入接口可能覆盖现有文件，不能把目标路径直接交给它。[Apple 替身写入 API](https://developer.apple.com/documentation/foundation/url/writebookmarkdata%28_%3Ato%3A%29)
6. **授权拒绝与恢复**。在 Info.plist 填写 `NSDesktopFolderUsageDescription`，如“用于在桌面创建或修复赛博拼豆的启动图标”。创建新文件与访问已有文件的授权行为不同，不假定必弹系统对话框。若被拒、目录不可写或操作取消，继续打开应用并明确显示图标未创建。设置里允许重试，也提供在 Finder 按住 Option 和 Command 将应用拖到桌面的指引。禁止申请完全磁盘访问权限或反复弹窗。[Apple 桌面权限说明](https://developer.apple.com/documentation/bundleresources/information-property-list/nsdesktopfolderusagedescription) 与 [Finder 替身操作](https://support.apple.com/guide/mac-help/mchlp1046/mac)

## 5. 桌面入口的发布门槛

入口图标采用原创高辨识度拼豆轮廓。Windows ICO 至少含 16、24、32、48、64、128、256 像素图层，Mac 使用包含标准及 Retina 规格的 ICNS 或平台资产目录。在深浅壁纸、缩放及小尺寸下确认轮廓能认出。桌面启动图标、系统托盘或菜单栏入口、游戏中的收纳盒各有用途。后两者无法代替桌面启动图标。

| 编号 | 验收操作 | 必须观察到 |
| --- | --- | --- |
| R01 | 本地全新标准账户，正常下载并安装，接受创建图标 | 桌面上恰有一个可识别的应用快捷方式或替身，桌面未被改壁纸，没有额外服务或默认开机启动 |
| R02 | 退出应用，移走安装文件并卸载 DMG 挂载卷，断网，从桌面打开两次 | 第一次进入应用，第二次唤醒同一实例。断网可用模板、导入 PNG/JPEG、拼豆、熨烫、相册、导出及重启恢复 |
| R03 | 桌面同名普通文件、链接指向别的程序、入口被手动删除 | 用户原文件不受影响。设置可重新创建或修复，重复点击不产生副本 |
| R04 | Windows 桌面重定向、Mac iCloud 桌面、桌面写入受限、用户拒绝创建 | 能定位实际桌面。失败时有可见反馈、替代启动方式与重试路径。玩家仍可制作，不伪报已创建 |
| R05 | 旧版装有作品和桌面入口，在保留同一用户数据情况下更新应用 | 图标仍指向新主程序。已完成作品、已解锁工具和未完成图纸完整。升级不重建用户主动删除或跳过的图标 |
| R06 | 卸载后重装，或 Windows 更换免安装目录 | 重装可读取原作品，重新授权修复后桌面图标可用。清理入口不影响用户其他文件 |

保留每个系统对应的安装录像、桌面截图、链接目标与验证日志。普通用户允许创建且桌面可写时，缺少可用桌面入口即判定未通过。权限拒绝用例的通过条件是如实说明和可恢复。

## 6. 升级、回滚与卸载

- **升级触发**。独立版由玩家主动下载新版安装包或替换应用。退出前停止新写入并确认存档完成。不要强杀仍在保存的应用。Windows 采用同路径安装并保留上一版回退副本到更新验证结束。Mac 由 Finder 进行整包替换，发行方保留上一个签名公证包。
- **迁移保护**。首次启动新版本前识别数据库版本和单实例锁。需要迁移时先通过 SQLite 一致性备份生成可验证快照，再在事务中迁移和检查。禁止只复制仍在写入的数据库主文件。迁移失败保留旧库、备份和错误原因，不创建空相册假装迁移成功。参考 [SQLite 在线备份接口](https://sqlite.org/backup.html)。
- **回滚边界**。更新尚未写入新格式数据时可恢复旧程序与原库。已有新版本作品后，旧程序遇到更高 schema 时必须拒绝写入并提示升级。应优先推进修复版本。如恢复迁移前快照，先保存完整当前库，再由玩家确认会回到哪个时间点。禁止自动用旧备份覆盖最新进度。
- **卸载边界**。Windows 仅按安装清单删除本应用文件、HKCU 安装记录与仍属于本版的快捷方式。Mac 将应用及对应替身移到废纸篓。两端默认保留作品库。数据清除走另一个有二次确认的流程，卸载器不得扫描或清除用户原图、导出图片、备份和无关目录。

## 7. 构建流水线与交付证据

| 阶段 | 输入与执行环境 | 输出与阻断条件 |
| --- | --- | --- |
| 每次合并 | 同一提交在 Windows 与真实 macOS 构建节点各跑 CMake 配置、构建、CTest，验证公共规则、存档与平台适配 | 日志和测试报告。任一端失败暂停进入打包 |
| 候选包 | 固定依赖、最终图标与资源，执行 Release 暂存和最小依赖检查 | 文件清单、按组件统计的体积、SBOM、许可证与变更说明。不得混入用户样例、调试文件、私钥或开发机路径 |
| 受保护签名环境 | 只接受已审核的候选标签。签名身份由密钥服务或受控钥匙串提供，普通构建任务无权读取 | 已签名安装器、已公证并附票的应用和 DMG。身份、验证、时间戳或公证异常则停止外发 |
| 干净设备测试 | Windows 11 x64 的标准账户，Mac 14.4 最低系统样机、Intel 与 Apple 芯片各一台且另覆盖当前稳定系统。设备可交叉覆盖 | R01–R06、性能基线、权限异常、双屏和大图存档测试，记录机型、OS、包哈希和测试结论。模拟运行不能代替原生架构验收 |
| 发布归档 | 对最终签名及附票后的包计算 SHA-256，保留版本、commit、依赖锁、符号与恢复说明 | 发行包和校验文件公开交付。调试符号、私有日志与签名凭证隔离保存。没有双端通过证据则维持候选状态 |

**依赖合规检查**。开工时确认 Qt 许可途径。选择开源路线时逐个核对实际链接模块、插件与第三方编解码库的许可，提供适用许可文本和声明，随发行物提供对应库的完整源码及改动，或提供满足适用许可的书面获取承诺和具体领取方式。保留用户依法替换与调试相关动态库的能力。重点核验 macOS 签名、Hardened Runtime 和未来分发条款对实际替换流程的影响。若不能满足条件，改用适当商业许可或调整依赖。动态链接本身不足以证明合规。参考 [Qt 官方开源许可说明](https://www.qt.io/development/open-source-lgpl-obligations)。同时留存安装器、模板、图标、音效和色卡的来源或授权记录。

## 8. Steam 的后续接入点

首版单机包无需 Steam App ID、Steam 客户端或自建服务器。单机交付验证通过、决定商店定价和维护责任后再单独立项。以下步骤供下一阶段使用。

1. 由发行方完成 Steamworks 开通和产品注册。仅在发行适配层处理平台启动与可选功能，公共规则、用户存档和图纸格式保持独立。未接入云同步时禁止声称可跨机恢复。
2. SteamPipe 为 Windows 和 macOS 各建一个按操作系统筛选的 depot，上传可直接运行的目录或已公证应用，不把独立版安装器或 DMG 作为商店启动目标。配置对应启动项及拥有这些内容的 package。Mac 优先指向完整应用包，核对 64 位和公证声明。[SteamPipe 上传与启动项](https://partner.steamgames.com/doc/sdk/uploading) 及 [Steam 平台要求](https://partner.steamgames.com/doc/store/application/platforms)
3. 在受限测试分支使用实际客户端验证下载、启动、桌面快捷方式、离线可用范围、更新、回退、卸载及与独立版共存。商店入口优先使用客户端提供的创建桌面快捷方式功能，实测不满足时补齐该渠道入口，不重复创建独立版链接。[Steam 测试说明](https://partner.steamgames.com/doc/store/testing)
4. Steam 与独立版共用同一系统账户下的作品库与实例互斥规则。若后续加入云存档，先解决多账户归属、版本冲突和可恢复快照。不对活跃 SQLite 文件及 WAL 做直接目录同步。
