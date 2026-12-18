# 动态客户端目录识别修正

客户文件中只需 JinlinLauncher.exe，放到客户端根目录，目录名称和盘符不限。根目录由登录器 EXE 的实际位置确定，不使用构建机路径、历史设置、快捷方式工作目录或本地列表。应包含 Binaries/Win64/MMOGame-Win64-Shipping.exe、Binaries/Win64/libcrypto-1_1-x64.dll 和 MMOGame/Config/00000.pak。

去掉“必须放到 swvenClassis 根目录”及“需要 SwvenAdapter 文件夹”的旧提示；缺文件时列出当前检测目录和具体缺项。游戏程序版本不匹配单独报错，保留版本校验，避免用不匹配的二进制偏移启动。辅助诊断代码的 C:/CQYH/swvenClassis 路径回退也已删除，必须使用当前运行记录的真实目录。

中文目录、空格目录、改名目录均已执行定向识别检查；同源组件释放、内置密钥、缓存损坏修复及未知 PAK 保护检查通过。Release 编译通过，已备份替换本地登录器，未重复游戏内验收。

SHA256：FA2DE7447E8476D0DDB05C208FF821DE879D4D3F458FAAF0CD296C08F6D7DFC3。

列表仍为 http://127.0.0.1:8080/http/list.txt，仅供本机测试，正式外发需改公网列表地址。密钥内置、不释放独立密钥文件的行为保留。远程服务器未动，无服务启停、无Git提交。
