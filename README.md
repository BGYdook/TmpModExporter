# TruckersMP 模组导出器

Windows 原生 C++ 工具。程序从 `%APPDATA%\TruckersMP\launcher-options.json` 读取顶层 `installPath`，按 TruckersMP 知识库中列出的文件扫描 ETS2 或 ATS 模组，复制到对应单人游戏 `mod` 文件夹并改为 `.scs`。源文件不会移动或修改。

主界面会显示从配置读取的 TMP 安装目录。可直接编辑路径后点“重新扫描”，也可点“浏览…”选择目录；程序会校验所选的 `installation` 文件夹。路径无效时弹窗说明并保留当前路径；有效目录中没有当前游戏的清单文件时也会提示，可修改路径或切换游戏。手动设置的目录仅在本次运行期间使用。

只扫描文章列出的 10 个模组：Scout car 的 3 个文件、配件包的 2 个文件，以及 ETS2 地图编辑的 5 个文件。ATS 下地图编辑项标记为仅限 ETS2。程序自动复制当前游戏中所有已找到的指定文件，不提供逐个选择；缺失文件会跳过。

## 使用

双击 `dist\TmpModExporter.exe`。导出位置固定为 Windows“文档”目录下当前游戏的 `mod` 文件夹，界面只显示位置，不提供修改入口。目标中已有同名 `.scs` 时直接覆盖，不显示确认框。复制完成后会弹窗显示新增、覆盖和失败数量；失败时还会列出失败文件。

点击“查看加载顺序”可查看内嵌的两张参考图。列表从上往下优先级递减；图中的 `hvt_tourvego` 是其他模组，不属于本工具的复制范围。

## 构建

安装 Visual Studio 或 Build Tools，并启用“使用 C++ 的桌面开发”工作负载，然后双击项目根目录的 `build.bat`。脚本自动查找 MSVC x64 编译器，将临时对象文件放入 `build\`，独立 EXE 输出到 `dist\TmpModExporter.exe`。

输出使用静态 MSVC 运行库，不需要额外安装 .NET 或 VC++ 运行库。运行需要 Windows 10 或更新版本。

## 文件

- `native\main.cpp`：界面、配置读取、扫描与导出逻辑。
- `native\assets\`：内嵌的 Windows 应用图标和模组加载顺序参考图。
- `native\resources.rc`：将参考图嵌入程序资源。
- `native\TmpModExporter.exe.manifest`：Common Controls 与进程声明。
- `build.bat`：唯一构建入口。
- `dist\TmpModExporter.exe`：可直接运行的发行文件。
