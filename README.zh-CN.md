# GTAVI Master

[English](README.md) | 简体中文

GTA VI 单机修改器项目。

gta6master 是一个独立的 Windows x64 修改器程序。运行 `gta6master.exe`，它会将同目录的 `gta6master.dll` 加载到可见游戏窗口所属的 VIctory runner。菜单由 DLL 内独立的 Win32/D3D11 窗口绘制，不修改 VIctory 源码，也不替换 VIctory 的 F1/F3 面板。

## 运行

发行包附带「使用说明.txt」，包含各个按钮的操作步骤、语言切换、更新和常见问题。[使用说明](使用说明.txt)

按平时的方式启动 VIctory 并进入单机剧情，打开 `gta6master.exe`。

窗口会列出可选进程窗口。选中游戏窗口，点 **注入 DLL**。默认按 **F5** 或 **Insert（Ins）** 打开菜单，可以拖动顶部标题区域移动窗口。菜单 **设置**页可更改两个菜单开关键和标点传送键，**Esc** 关闭菜单。

有多个游戏窗口时，根据列表标题和 PID 选择正确的实例。加载器每 2.5 秒刷新一次，也可以点 **刷新**。

选中已加载的实例并点 **卸载 DLL**，VIctory 会继续运行。也可以用同目录的命令行版：

```powershell
.\gta6master-cli.exe list
.\gta6master-cli.exe attach <PID>
.\gta6master-cli.exe detach <PID>
```

加载器按 runner 可执行文件名识别 VIctory 窗口。新版本的标题即使显示为 `Americas | VIctory` 也能被找到。若使用改名的 runner，加载器会跳过它。

## 界面语言

通过加载器的 **语言**（英文界面为 **Language**）菜单选择 **跟随系统**、**English** 或 **简体中文**。加载器会立即切换，并为当前 Windows 用户保存选择。游戏内菜单在下次打开时应用该设置。

**跟随系统**读取 Windows 显示语言，系统语言不受支持时使用英语。如果系统没有微软雅黑和宋体，游戏内菜单也会使用英语。语言设置覆盖内置界面，命令行输出、诊断详情和 Lua 脚本文案沿用各自的语言。

内置文案集中在翻译表中，每条文案包含中英文翻译。修改翻译时需保持格式占位符和 `###` 后的 ImGui 控件标识一致。[翻译表](src/translations.inc)

## 当前功能

用户实机反馈（2026-11-30）：生命、刷车正常。本轮新增的载具维修、追踪器和传送撤销功能尚未在模拟器内实测。

- **会话**页面显示游戏进程 PID。
- **日志**页面显示最近运行日志，**会话**页面显示日志文件路径。
- **玩家**页面提供本地角色无敌、恢复体力、向上弹射、脱困、清除通缉等级、设置最高通缉等级和传送到地图标点。向上弹射保留水平速度，步行时作用于角色，乘坐载具时作用于当前载具。脱困仅步行时发送清除当前任务请求，可能取消任务过场中的动作，且游戏不提供完成读回。乘坐载具时传送整辆载具，步行时传送玩家。Native 请求在游戏脚本线程执行。
- **设置现金**位于**玩家**页面。输入大于或等于零的整数，点击**设置现金**，将当前角色的现金余额设为该金额。操作在游戏脚本线程中查找当前库存里的现金条目，写入后读取确认。失败原因会显示在状态栏和日志中。
- **通缉等级**位于**玩家**页面，菜单会异步显示游戏读回的当前星级，也可设置 0 到 6、清除星级、修改最高等级或启用永不通缉。Native 查询在游戏脚本线程运行。
- **生命值**在**玩家**页面打开时刷新，显示当前生命和最大生命。点击**恢复生命**将生命设为当前上限，并读取确认结果。
- **快速奔跑**位于**玩家**页面，可调节 0.2x–5x 移动倍率。开启时按游戏脚本周期应用，关闭、切换角色或卸载时恢复为 1.0。
- **玩家防护与移动**提供清除血迹/湿润状态、0.2x–5x 快速奔跑倍率、关闭重力、六部位护甲补满、禁止倒地、防止被抓走、隐身、无限呼吸和穿墙。快速奔跑和关闭重力会在每个脚本周期重新应用，关闭、切换角色或卸载时恢复。防抓取只有在请求的 flag 通过读回后才报告成功；连续三次读回不完整时会停止，并仅恢复本功能新增的位。无限呼吸在空气计时超过阈值时请求游戏补气并读回验证，连续失败会自动停止。穿墙关闭菜单后使用 WASD 移动、空格/Ctrl 升降、Shift 三倍加速，方向跟随镜头；在载具中移动当前载具。菜单打开或游戏失去焦点时暂停移动。未确认语义和单位的延长憋气控制已移除。
- **人物生成**输入 64 位游戏模型 key 后查询目标版 Ped 模型条件，等待流送并在玩家前方创建。最多跟踪 8 个本工具返回的实体句柄，清理/卸载时只删除这些实体。目前没有 Ped 模型目录，PC 修改器的保镖关系与任务/武器管理尚未迁入。
- **属性**页面可分别设置露西亚、杰森的四项属性等级（0–100）、犯罪档案等级（0–3）和伴侣关系点数（0–100）。属性同时更新对应统计项；犯罪档案按步骤转换并回读等级确认；伴侣关系点数会同步对应等级。这些操作会改变角色进度。
- **通过库存交易增加现金**将输入金额作为增量，范围为 1–10,000,000，每批最多 100,000，等待读取到预期余额后才继续下一批。超时停止且不重复提交，已提交请求仍可能完成。原有**设置现金**按钮继续直接设置目标余额。
- **载具**页面提供只读速度/发动机状态、修复、自动维修、移除追踪器、进入最近载具、引擎开关、清洁、扶正、车灯模式、打开/关闭车门、双闪和车内灯、手刹、烧胎、警报、安全带保护、关闭当前载具重力和 0–14 号自定义件切换，并在自定义件操作后读取状态确认。烧胎开启期间每 750 毫秒重应用，离车、换车和卸载时自动关闭。关闭重力会跟随当前载具重应用，离车、换车、关闭选项或卸载时恢复跟踪载具的重力。可启用“关闭菜单后显示速度表覆盖层”，菜单关闭后在游戏窗口底部显示车速和发动机状态；菜单开关键可在设置页更改。覆盖层开关和 mph/km/h 单位选择会保存在当前 Windows 用户的 gta6master 注册表设置中。最近载具操作选择 75 米内驾驶位空闲的最近车辆，每秒限一次，并读取当前车辆确认进入结果。维修会逐个检查六个轮胎，修复爆胎并回读状态。追踪器移除会确认部件消失并在等待期间有限重试。目标版锁定和热启动 Native 已分析。锁状态读取复用 setter 自身的专用动态池 accessor 并通过代码签名检查，实际效果仍待模拟器验证。请先进入需要操作的载具。
- **载具资源**提供防弹轮胎、氮气套件与持续补充。氮气沿用游戏本身的操作，安装后查询部件确认；关闭、下车、换车和卸载时请求恢复原装部件，失败时停止自动安装。
- **车辆生成**内置 329 个候选车型，支持 24 个已有分类及“其他”、按显示名称或内部名搜索，并保留复制当前乘坐载具车型。菜单可显式刷新游戏运行时车型目录，新发现的车型也能搜索和选择，暂归“其他”；该目录及名称尚待模拟器验证。筛选不会更换已选车型，点击前可查看“已选车型”。名称缺失时显示内部名或完整模型 key；目录不需要额外文件。在前方选择空地，设置 5–30 米距离后点击**在前方生成载具**。模型通过当前构建的有效性和载具类型检查、加载后提交一次请求，再检测目标附近的新载具。可选“进入刚生成的载具”，只有识别到唯一新车后才提交上车 Native，并读回当前载具确认。生成后解锁复用 setter 的专用 lock-record accessor 并进行状态读回，模拟器效果仍待验证。**停止等待**释放模型请求并停止观察，已经交给游戏的生成请求仍可能完成。复制车型不复制改装和损伤。329 为静态候选数，尚未逐车型实机验证；船艇、飞行器需合适场地，挂车和列车可能需要专用创建流程。
- **武器**页面可按名称搜索或按分类筛选，选中后可请求获取武器，菜单在确认入库后显示结果；也可装备当前角色已持有的所选武器，并读回确认当前装备。补弹作用于已装备的武器，无限弹匣有独立开关。
- **玩家 → 体力倍率**可设置 0 到 5 倍的消耗及恢复倍率，并可恢复原倍率。体力数值与生命值一起刷新。
- **无限体力**开关每 0.5 秒为当前角色补满体力，角色切换后继续应用。关闭后停止周期补充，恢复正常消耗；**恢复体力**单次按钮仍然可用。
- **玩家 → 无限专注（不消耗）**阻止 Scarlett `1.0.2.1` 当前专注槽的扣减，不会补满当前值，也不会改变专注上限等级。取消勾选后恢复正常消耗。已完成静态核查及拦截测试，剧情模式效果尚待实机验证。
- **地图**页面提供标点传送和地点收藏。输入名称保存当前位置及朝向，保存同名地点会更新原记录。选中地点可传送或删除。地点保存在 `%LOCALAPPDATA%\gta6master\locations.txt`，重新加载修改器后仍然保留。
- **传送加载流程**会跨多次脚本更新请求目标区域碰撞并检查就绪，然后应用位置和朝向。标点传送查询地面高度，收藏传送保留记录高度；支持取消、12 秒超时和切换角色/载具时停止，结束清理加载焦点并读取位置确认。成功传送后可以撤销一次，回到传送前同一角色及实体的位置。
- **世界**页面可设置小时和分钟、保持所选时刻、暂停/恢复游戏时钟、调整时钟速度、应用 0.1 到 1 倍慢动作，以及选择游戏实际加载的天气。暂停时钟使用目标 `PAUSE_CLOCK`/`_IS_CLOCK_PAUSED` Native 并读回状态，关闭或卸载时按快照所有权恢复。PC 修改器在睡眠阶段放行并重新冻结时钟的逻辑尚未迁入。未识别名称的天气通过 hash 区分。速度和天气均提供恢复原设置的按钮。
- **脚本**页面加载本地 Lua 脚本。脚本可以创建自己的 ImGui 页签，并通过 `gta6master.native.invoke` 调用游戏 Native。发行包附带快捷操作、Native 调用和玩家坐标读取示例。
- DLL 通过专用退出事件和 `FreeLibraryAndExitThread` 支持正常卸载与重新加载。

临时角色及载具开关在菜单隐藏时继续作用于当前实体。关闭、切换实体或卸载时，会在脚本线程请求恢复保存的原设置；脚本线程停滞时可能无法完成，日志会记录该情况。现金和角色进度属于实际变更，不随临时开关恢复。最新验证版 DLL 已放到标准 Release 输出路径，加载器和 GUI 冒烟测试通过，但当前没有运行中的 Victory 游戏目标，因此无限体力、动态车型目录、脱困和进入最近载具等功能尚无本版实机验证。动态车型目录可从运行时目录刷新，并与静态车型候选合并；车辆解锁现复用目标 setter 的专用 lock-record accessor，模拟器状态读回仍待验证，完整车辆 Mod 商店尚未接入。[PC 修改器分析与迁移清单](analysis/pc-modifier-review.md) · [车辆生成 IDB 分析](analysis/vehicle-spawn-scarlett.md) · [武器获取 IDB 分析](analysis/weapon-acquisition-scarlett.md)

Lua 脚本放在 `%LOCALAPPDATA%\gta6master\scripts`，每个 `.lua` 文件可注册一个或多个页签。保存脚本后，在 **脚本**页面点 **重新加载脚本**。

```lua
gta6master.register_tab("我的菜单", function(ui)
    ui.text("单机脚本示例")
    if ui.button("写入日志") then
        gta6master.log("菜单按钮已点击")
    end
end)
```

目前脚本控件 API 包含 `ui.text`、`ui.button`、`ui.checkbox`、`ui.slider_int` 和 `ui.separator`。周期任务通过 `gta6master.on_tick(interval_ms, callback)` 注册，间隔范围为 16 到 60000 毫秒，即使菜单隐藏也会运行。`gta6master.on_event(name, callback)` 支持 `menu.open` 和 `menu.close`，回调收到事件名参数。

`gta6master.native.invoke(hash, signature, args, callback)` 接受 Lua 整数、十进制字符串或 `0x` 十六进制字符串作为 64 位 Native hash。签名由脚本指定，例如 `{ args = { "ped", "bool" }, returns = "void" }` 对应 `{ ped, true }`。支持 `bool`、`int8/uint8`、`int16/uint16`、`int32/uint32`、`int64/uint64`、`float`、`double`、`pointer`、`string`、`guid`、`ped`、`entity` 和 `vector3`。整数指针地址可用 Lua 整数或十六进制字符串传入。字符串参数按 NUL 结尾缓冲区地址传递，字符串返回签名按指针地址整数返回。GUID、Ped 和 Entity 的参数与回调结果均使用 `{ low, high }` 数组，下标 `1` 和 `2` 分别存放低位和高位的 64 位 Lua 整数。Vector3 使用含三个数字的数组表。每个调用最多占用 32 个 Native 参数槽。

成功入队返回 `true, request_id`。参数、签名或运行时检查失败时返回 `nil, error`。异步执行后的回调收到 `true, result`、`true`（`void` 返回）或 `false, error`。完整示例见 `examples/native_invoke.lua`。脚本错误会写入日志并停用对应脚本。脚本以 Lua 5.4 源码加载。

### Lua 内存接口

`gta6master.memory` 提供以下异步接口。提交成功返回 `true, request_id`，提交失败返回 `nil, error`。执行失败时回调收到 `false, error`。

| 接口 | 成功回调 |
| --- | --- |
| `find_pattern(module, section, pattern, callback)` | `callback(true, address)` |
| `read(address, type, callback)` | `callback(true, value)` |
| `write(address, type, value, callback)` | `callback(true)` |
| `read(address, "bytes", length, callback)` | `callback(true, data)` |
| `write(address, "bytes", data, callback)` | `callback(true)` |

`find_pattern` 在一个 PE 节的可读区域内查找唯一匹配。模块可以是 `"game"`（已识别的游戏映像）、`"self"`（当前进程的主程序）或已加载模块的文件名。节名示例为 `".text"`，特征示例为 `"48 8B ?? 89"`，其中每个 `??` 匹配一个字节。特征最多 256 字节，零匹配和多重匹配会分别报错。

地址使用非零 Lua 整数、十进制字符串或 `0x` 字符串。类型支持 `bool`、`int8/uint8`、`int16/uint16`、`int32/uint32`、`int64/uint64`、`float`、`double` 和 `pointer`。`bool` 占一个字节，`pointer` 占八个字节。高位为 1 的 `uint64` 值在 Lua 中用带符号整数保留原始位。原始字节以可包含 NUL 的 Lua 字符串表示，单次访问 1 到 65536 字节。写入目标须为可写的非执行页面。

扫描在单独的后台线程执行。所有读写请求在内存工作线程按提交顺序执行，回调由 Lua 调度器执行。扫描、读写和 Native 队列各自调度，可以在完成回调里提交下一步。游戏可能同时修改这些数据，多字段读取结果可能来自不同更新时刻。重载会取消旧脚本尚未开始的内存请求并丢弃旧回调，已经开始的写入可能完成。

日志文件保存在 `%LOCALAPPDATA%\gta6master\logs\gta6master-<PID>.log`。Native handler 扫描、签名校验、hook 安装、玩家 Native 探测、请求队列和卸载状态都会记录。写文件由 DLL 的日志线程完成，游戏脚本更新点只投递一条内存日志。

Native runtime 按 PE 时间戳和映像大小识别 Scarlett `1.0.2.1`，验证 Native stub 与脚本更新签名后才安装 MinHook。Native handler 从映像的 Exception Directory 动态解析。任务队列直接从已 hook 的游戏脚本更新函数消费，避免 TLS 线程指针访问。

本机 `game_scarlett_master.exe` 的 SHA-256 为 `E95020B2FA4A721DB3DF59FDECF75621730AC559D8835252F6C3B658D5A08993`。生命读取与恢复、修复载具和补充弹药接口的参数及返回值布局已与此文件核对，实际游戏效果仍待确认。生命功能使用新版 Native 清单中的整数读取接口。[ScriptHookVI Native 适配说明](https://github.com/larpingvibecoder/gta-vi-scripthook/blob/main/docs/natives-database.md) · [GTA VI Native 数据库](https://github.com/OnlyMoisties/gta6-native-db)

无敌、恢复体力和通缉等级 Native hash 均在本机 Xbox 映像的 `.text` 中唯一命中。公开数据库的 `confirmed` 标记来自其对应平台，Xbox 上的实际效果仍需逐项验证。无敌已在当前游戏构建中启用。恢复体力和通缉操作调用 `SET_PED_STAMINA_FULL_FRACTION(ped, 1.0)`、`SET_PLAYER_WANTED_LEVEL(ped, 0)` 与 `SET_MAX_WANTED_LEVEL(level)`。[ScriptHookVI Native 适配说明](https://github.com/larpingvibecoder/gta-vi-scripthook/blob/main/docs/natives-database.md) · [GTA VI Native 数据库](https://github.com/OnlyMoisties/gta6-native-db)

## 构建

GitHub Actions 会在推送到 `main`、向 `main` 提交 PR 或手动运行时构建 Windows x64 Release。进入仓库的 **Actions → Windows build**，打开成功的运行，在 **Artifacts** 中下载 **GTAVI-Master-windows-x64**，解压即可取得程序 ZIP。包内包含程序、使用说明、Lua 示例和许可证。自动构建使用 `BUILD_TESTING=OFF`。

需要 Visual Studio 2022 的 C/C++ 工作负载和 CMake 3.24+。项目固定使用 Lua 5.4.8，CMake 在构建时静态编译 Lua。

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
cmake -S . -B build/gta6master-package-build -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
cmake --build build/gta6master-package-build --config Release --parallel
cmake --install build/gta6master-package-build --config Release --prefix build/gta6master-release
New-Item -ItemType Directory -Force build/gta6master-distribution
Copy-Item build/gta6master-release/gta6master.exe,build/gta6master-release/gta6master-cli.exe,build/gta6master-release/gta6master.dll,build/gta6master-release/README.md,build/gta6master-release/README.zh-CN.md,build/gta6master-release/LICENSE,build/gta6master-release/LICENSE-Dear-ImGui.txt,build/gta6master-release/LICENSE-MinHook.txt,build/gta6master-release/LICENSE-Lua-5.4.txt build/gta6master-distribution
New-Item -ItemType Directory -Force build/gta6master-distribution/examples
Copy-Item build/gta6master-release/examples/quick_actions.lua build/gta6master-distribution/examples
Copy-Item build/gta6master-release/examples/native_invoke.lua,build/gta6master-release/examples/position_probe.lua build/gta6master-distribution/examples
Compress-Archive -Path build/gta6master-distribution/* -DestinationPath build/gta6master-x64.zip -Force
```

Dear ImGui 使用固定版本 `v1.92.6`，MinHook 使用固定版本 `v1.3.4`。下载归档 SHA-256 会在配置时校验。若根目录提供 `imgui-v1.92.6.tar.gz` 和 `minhook-v1.3.4.tar.gz` 则使用本地归档。发行包附带 MIT 项目许可证，以及 Dear ImGui、MinHook 和 Lua 的许可证。 [项目许可证](LICENSE)

CTest 使用独立的 Win32 测试宿主，验证注入、启动日志、菜单初始隐藏、标题拖动命中区域、控件区域、窗口显示与关闭、卸载日志和重新加载。Insert/Esc 需要在真实桌面中游戏获得焦点时验证。实机已验证加载器识别正确 runner、DLL 能进入本机游戏进程，文件日志包含 6818 个 Native handler 与 hook 初始化记录，VIctory 持续响应。
