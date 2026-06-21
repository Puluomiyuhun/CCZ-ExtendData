# CCZ-ExtendData

曹操传 Mod《楚汉韩信传》扩展系统 DLL 插件。

## 用途

注入游戏进程后，为游戏提供以下扩展功能：

- **特技系统**：每个武将最多 256 个特技槽，支持经验成长和等级升级
- **策略系统**：每个武将最多 32 个策略槽
- **锻造系统**：读取配方文件，支持材料合成
- **塔防地图**：随机种子生成迷宫式塔防路径
- **扩展存档**：将扩展数据读写为 `.EXS` 文件
- **UI 扩展**：在游戏菜单追加「扩展系统」菜单，包含特技学习和锻造大商店对话框

## 工作机制

1. DLL 注入游戏进程后，通过 `SetWindowLong(GWL_WNDPROC)` 挂钩游戏窗口过程
2. 将自身函数指针写入游戏内存 `0x4F0000` 固定地址表，供游戏脚本通过 `call [0x4F00xx]` 回调

## 运行时依赖的数据文件

以下 `.e5` 文件需放置在游戏目录下（不含于本仓库，需由 [CCZ-ExtendModifier](https://github.com/Puluomiyuhun/CCZ-ExtendModifier) 生成）：

- `Effect.e5` — 特技数据
- `MeffStudy.e5` — 策略数据
- `Forge.e5` — 锻造配方

## 开发环境配置

### 环境要求

- Visual Studio 2019 或更高版本
- 工作负载：**使用 C++ 的桌面开发**（含 MFC）
- 目标平台：x86（32位）

### 编译步骤

1. 克隆仓库

```bash
git clone https://github.com/Puluomiyuhun/CCZ-ExtendData.git
```

2. 用 Visual Studio 打开 `ExtendData.sln`
3. 选择 `Release | x86` 配置
4. 生成解决方案（F7）

编译产物 `ExtendData.dll` 位于 `Release/` 目录。

### 使用方式

将 `ExtendData.dll` 通过 DLL 注入工具（如 Winject）注入游戏进程 `Ekd5.exe`，或在游戏启动器中配置自动注入。
