# DeskNote

Windows 桌面便签：半透明待办清单，可置底在桌面 / 置顶 / 普通窗口，可折叠成贴边胶囊。单个 exe（约 290KB），不依赖 .NET 和 C 运行库，空闲时私有内存约 3～5MB。

<p align="center"><img src="docs/images/hero.png" width="760" alt="便签和右键菜单"></p>

## 下载

到 [Releases](https://github.com/yophon/desknote/releases) 下载 `DeskNote.exe`，放到任意文件夹直接运行，不用安装。要求 Windows 10 1903+ / Windows 11。
exe 没有代码签名，第一次从网上下载运行时 Windows 可能提示「已保护你的电脑」，点「更多信息」→「仍要运行」。程序每天会问一次 GitHub 有没有新版，有就提醒（设置 →「关于」里可以关掉）。

## 功能

- 便签：双击新增或编辑，拖左边距排序，勾选框，撤销/重做（Ctrl+Z / Ctrl+Y），条目里的链接（Ctrl+单击打开），彩色 emoji
- 子项：条目可以缩进成上一条的子项（最多三级），编辑时 Tab / Shift+Tab，或者按住左边距左右拖；点左边的箭头收起 / 展开子项，收起时右边显示完成几条；勾父项连子项一起勾，删父项连子项一起删
- 便签链接（索引）：右键「链接到便签」或「添加便签链接」，单击这一条就打开那张便签（隐藏着的临时显示，胶囊展开），显示的是那张便签现在的标题；「转成便签」把一条（连子项）拆成一张新便签，原处换成链接
- 图片：Ctrl+V 粘贴截图或复制的图片，把图片文件拖到便签上，或右键「添加图片…」；点图片用系统的看图程序打开，双击改说明文字
- 提醒：条目右侧的提醒标签，到点弹系统通知并变红；可以每天 / 工作日 / 每周重复（到点后顺延到下一次）；程序没开着时错过的提醒下次打开补上
- 外观：右键菜单「外观」里直接调背景/文字颜色、不透明度、字号、粗细、文字阴影，实时生效
- 胶囊：折叠后贴边自动缩进；鼠标移上去直接展开成便签，能勾选、编辑、右键，移开就收回（正在编辑、菜单或对话框开着时不收）；点标题栏的图钉固定展开
- 全局快捷键（默认 Ctrl+Alt+N）把所有便签临时提到最前；托盘菜单
- 快速添加（默认 Ctrl+Alt+J）：弹出小输入框，回车就加到选定的便签（便签右键菜单里选）
- 便签管理：所有便签一览、搜索，单独隐藏某张（只在这台电脑上）、定位、改设置
- 回收站（不自动清理）、每日自动备份（保留 14 天）、开机自启（exe 挪位置后打开一次即自动修正）
- 同步到 gopan（MCP 密钥；连着实时推送；两边同时改了同一张时按条目合并；图片一起同步，密钥要有「上传文件」权限）。gopan 网页和安卓 App 里能看、改、新建便签
- 界面跟随系统深浅色和强调色（Win11 样式）
- 有新版时提醒（每天问一次 GitHub Releases，不会自动下载）

<p align="center"><img src="docs/images/capsule.png" width="480" alt="胶囊和鼠标移上去展开的便签"></p>
<p align="center"><img src="docs/images/dialogs.png" width="760" alt="快速添加、设置提醒、设置、便签管理"></p>

## 构建与运行

- 构建：`build.cmd [输出路径]`，默认输出到仓库根目录的 `DeskNote.exe`。需要 VS 2022 Build Tools 的 C++ 工具和 Windows SDK
- 运行要求：Windows 10 1903+ / Windows 11
- 数据：`%APPDATA%\DeskNote`（`notes\<id>.json`、`images\`、`trash.json`、`settings.json`、`sync.json`、`backups\`）

## 代码

C 风格 C++，不带 C 运行库（自己的内存、字符串、JSON），Direct2D + DirectWrite 软件渲染，绘图对象空闲几秒后整体释放。

代码分层，为出 macOS、Linux 版做准备（计划和进度见 `docs/PORTING.md`）：`src/core` 和 `src/ui` 不引用任何系统头文件，Linux 上能编译；系统相关的都在平台目录里。

| 文件 | 内容 |
|---|---|
| `src/core/rt.*` | 最小运行时：内存、动态数组、字符串（wchar_t，Windows 上 UTF-16、其他系统 UTF-32）、UTF-8、时间换算、文件、SHA-256 |
| `src/core/plat.h` | 平台层接口：线程、原子操作、HTTP、密钥保护（rt.h 里标着「各平台实现」的文件、时钟函数也算） |
| `src/core/json.*` | JSON 解析和写出 |
| `src/core/store.*` | 便签、回收站、设置的读写，每日备份 |
| `src/core/syncengine.*` | 同步引擎：gopan MCP 客户端、同步状态、一轮同步的计算、三方合并、实时推送连接 |
| `src/core/links.*` | 条目里的链接识别 |
| `src/ui/gfx.h` | 绘图接口：图形、文字排版、光标和选区的命中测试 |
| `src/ui/window.h` | 窗口和输入接口：对话框、弹出窗口、便签窗口、事件、输入法、剪贴板、原生输入框、屏幕 |
| `src/ui/shell.h` | 系统外壳接口：托盘、通知、全局快捷键、开机自启、定时器、文件夹监视 |
| `src/ui/app.*` | 程序主体：便签增删、回收站、提醒、同步联动、外部修改、提到最前、托盘菜单 |
| `src/ui/note.cpp` | 便签窗口：绘制、编辑、排序、撤销、胶囊、右键菜单 |
| `src/ui/menu.*` | 主题和仿 Win11 的弹出菜单 |
| `src/ui/dialogs.cpp` | 设置、回收站、设置提醒、便签管理 |
| `src/ui/sync.cpp` | 同步调度：什么时候同步、同步完怎么改便签 |
| `src/win/` | Windows 外壳：`app_win.cpp`（入口、托盘、通知、快捷键、开机自启、主循环）、`window_win.cpp`（窗口和输入）、`gfx_d2d.cpp`（Direct2D + DirectWrite）、`image_win.cpp`（图片：WIC 解码缩放、剪贴板位图转 PNG）、`ui_win.cpp`（画布、系统主题）、`plat_win.cpp`（WinHTTP、DPAPI 等）、`crt_win.cpp`（替代 C 运行库）、`selftest.cpp` |
| `src/posix/plat_posix.cpp` | 平台层的 macOS / Linux 实现（还没接 HTTP 和密钥保存） |

## 发布

改 `src/core/version.h` 里的三个版本号（`APP_VERSION_MAJOR` / `MINOR` / `PATCH`，程序里显示的版本和 exe 文件属性里的版本都从这里来），提交后打同名标签（如 `v2.1.0`）推上去：`.github/workflows/release.yml` 会编译、跑回归测试，再把 `DeskNote.exe` 发到 Releases。

## 测试与调试

- 回归测试：`powershell -NoProfile -ExecutionPolicy Bypass -File tests\selftest.ps1`（编译到临时目录，用临时数据跑两轮自测；有 python 时连 `tests\mock_gopan.py` 测同步）
- 核心测试（只测 `src/core`，各平台同一套）：Windows `tests\coretest.cmd`；Linux / macOS `sh tests/coretest.sh`（要 C++17 编译器；还会检查 `src/ui` 能不能编译）
- 独立数据目录：`DeskNote.exe --data <目录>`（不影响正在用的便签，也不改开机自启）
- 内存诊断：`DeskNote.exe --data <测试目录> --memdiag <结果文件>`
- 直接打开界面：`--open trash|settings|reminder|edit|capsule|caphover|hover|menu|menu1|menu2|traymenu`；`--theme light|dark` 强制深浅色
- 图标：`powershell -File tools\make-icon.ps1 DeskNote.ico`

## 历史

1.x 是 WPF（.NET Framework 4.8）版本，2.0 起换成现在的原生版，数据格式不变。旧版源码在标签 `wpf-1.2.1`。

## 许可证

[MIT](LICENSE)。
