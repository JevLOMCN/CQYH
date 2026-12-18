# 无双独立视觉补丁加载器

该项目只重建已掌握源码的 `libogg_64.dll` 代理；不替换当前3.8MB `dll1.dll`，不修改登录认证、品牌、文档配置或游戏协议。它保留64个Ogg导出及到 `libogg_original.dll` 的相同forwarder。

加载顺序：

1. Shipping导入libvorbisfile_64，后者导入libogg_64。
2. 代理在独立工作线程中加载同目录原dll1，调用原start_net、start_plugin。
3. 如果同目录存在固定文件 `ws_105_visual_patch.dll`，加载并调用以下入口：

```cpp
extern "C" __declspec(dllexport) DWORD WINAPI WsVisualPatchStart(void);
```

初始化在loader lock外执行，0表示启动请求成功，其它返回值记入dll1_loader.log。缺少独立补丁或补丁拒绝初始化均不卸载原dll1、不终止原有游戏。补丁本身必须验证完整Shipping身份及实际目标字节；初始化顺序不等同于其它异步hook已经就绪，不能盲目覆盖原dll1已经改成jmp的入口。

## 构建与验证

```powershell
cmake -S . -B D:\1.05\client-build-105\ws-loader-build -G "Visual Studio 17 2022" -A x64
cmake --build D:\1.05\client-build-105\ws-loader-build --config Release --parallel 2
ctest --test-dir D:\1.05\client-build-105\ws-loader-build -C Release --output-on-failure
```

可发布产物仅为 `staging\Release\libogg_64.dll`。`fixture\Release` 中的dll1.dll、ws_105_visual_patch.dll是自制测试桩，不能用于客户端。测试host在自己的目录中仅加载这些测试桩，验证原start_net/UI先于视觉入口，未执行真实dll1、未启动真实游戏。生产加载后的效果仍需实际客户端验证。

本次静态PE对比验证64个导出名称与forward目标全相同、新代理仍只依赖KERNEL32。详细证据在工作区compat-audit-20261127/client-plugin-pe-inventory.json、ws-loader-export-verification.json、ws-loader-tests.log。
