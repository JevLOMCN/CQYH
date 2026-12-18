# 金鳞登录器（.NET 8）

可编译 WinForms 登录器（产品名 **金鳞登录器**）。

## 统一发布入口

本地验收和正式发布统一维护本目录的源码。界面、账号登录、进度提示和游戏协议改动均在这里完成。

| 用途 | 运行命令 | 输出 |
|---|---|---|
| 本地验收 | `publish-local.cmd` | `dist-local/JinlinLauncher-Local.exe` |
| 正式发布 | `publish.cmd` | `dist/<LauncherName>.exe` |

本地版使用 127.0.0.1 的 8080 列表和 8011 账号服。正式版读取 `LauncherBuild.props`。两个命令共用编译和混淆目录，请依次执行。发布前检查输出中的列表地址与账号服地址。

修改 `SwvenAdapter/Runtime` 后，先重新生成内置运行组件，并同步 `bootstrap.zip` 和 `bootstrap.manifest.json`。两个入口都会核验该组件包。

## 工程结构

| 路径 | 说明 |
|------|------|
| `Wushuang.Launcher.Core` | net8.0：列表加解密、账号协议、更新、启动、本地配置 |
| `Wushuang.Launcher` | net8.0-windows WinForms 皮肤 UI |
| `LauncherBuild.props` | 显示名 / ListUrl / AccountServer / ListKey / ClientKey / DocumentsGameFolder |
| `publish.ps1` / `obfuscar.xml` | 混淆 + 单文件发布 |

## 构建

```powershell
cd C:\WSCY\CQYH_无双\login-dotnet8
dotnet build -c Release
```

## 发布

```bat
:: 推荐（不受执行策略限制）
publish.cmd

:: 或
powershell -NoProfile -ExecutionPolicy Bypass -File .\publish.ps1

:: 跳过混淆
publish.cmd -SkipObfuscar
```

产物：`dist\<LauncherName>.exe`（名称取自 `LauncherBuild.props`；内部程序集名固定为 `JinlinLauncher`）。

首次混淆会安装 `obfuscar.globaltool` 到 `tools\`。改名称/URL/密钥后务必重新执行 `publish.cmd`（不要只改 props 就用旧 exe）。

## 运行时文件

| 文件 | 说明 |
|------|------|
| `launcher.json` | 客户端目录 / LaunchMode / 超时等（旁路 exe） |
| `remembered-login.dat` | DPAPI 记住密码 |
| `Logs\launcher-yyyyMMdd.log` | 运行日志 |
