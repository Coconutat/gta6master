# GTAVI Master

[English](README.md) | 简体中文

GTA VI 单机修改器项目。

gta6master 是一个独立的 Windows x64 修改器程序。运行 `gta6master.exe`，它会将同目录的 `gta6master.dll` 加载到可见游戏窗口所属的 VIctory runner。菜单由 DLL 内独立的 Win32/D3D11 窗口绘制，不修改 VIctory 源码，也不替换 VIctory 的 F1/F3 面板。

## 运行

发行包附带「使用说明.txt」，包含各个按钮的操作步骤、语言切换、更新和常见问题。[使用说明](使用说明.txt)

按平时的方式启动 VIctory 并进入单机剧情，打开 `gta6master.exe`。

窗口会列出可选进程窗口。选中游戏窗口，点 **注入 DLL**。默认按 **F5** 或 **Insert（Ins）** 打开菜单，可以拖动顶部标题区域移动窗口。菜单 **设置**页可更改两个菜单开关键和标点传送键，**Esc** 关闭菜单。

菜单会根据 Windows DPI 和屏幕可用空间调整尺寸。各功能页独立滚动，窗口较窄时标签栏仍可滚动访问；玩家、载具、武器、地图和世界页面按功能分组，底部状态栏固定显示最近操作状态。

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
- **玩家**页面提供本地角色无敌、恢复体力、按参考 trainer 赋予 Ped 18 m/s 垂直速度的弹射操作、脱困、清除通缉等级、设置最高通缉等级和传送到地图标点。可把另一位主角带到身边，或在其位于可玩区域时传送玩家/当前载具到其附近。无敌按 PC 参考菜单保存并恢复 proof mask 与可受伤状态，同时应用实体无敌。脱困仅步行时发送清除当前任务请求，可能取消任务过场中的动作，且游戏不提供完成读回。乘坐载具时传送整辆载具，步行时传送玩家。Native 请求在游戏脚本线程执行。
- **通缉等级**位于**玩家**页面，菜单会异步显示游戏读回的当前星级，也可设置 0 到 5（先清除再提升）、清除星级、修改最高等级 0 到 6 或启用永不通缉。参考 trainer 中的三个开关也可禁用通缉系统、让所有人忽略玩家或让警察忽略玩家。关闭永不通缉后最高等级按参考菜单恢复为 5。Native 查询在游戏脚本线程运行。
- **生命值**在**玩家**页面打开时刷新，显示当前生命和最大生命。点击**恢复生命**将生命设为当前上限，并读取确认结果。最大生命控件按参考 trainer 的 100–10,000 范围同时设置最大值和当前值；生命恢复倍率可设为 0 到 20 倍。
- **快速奔跑**位于**玩家**页面，可调节 0.2x–5x 移动倍率。开启时按游戏脚本周期应用，关闭、切换角色或卸载时恢复为 1.0。
- **玩家防护与移动**提供参考 PC 菜单组合无敌、六部位护甲补满、六项生命指标恢复/维持/按比例设置、专注消耗锁定、醉酒效果、步行第一人称视角、清除血迹/湿润、特殊能力激活与禁用、射线命中秒杀/传送、自动向前行走、0.2x–5x 快速奔跑倍率、关闭重力、禁止倒地、隐身、无限呼吸和穿墙。专注锁只阻止匹配的 Scarlett 1.0.2.1 Focus meter 扣减，正向变化仍由游戏原逻辑处理。两项射线功能按参考 Lab 的开火检测及 shape-test 流程在游戏脚本线程执行。自动行走按参考 trainer 默认 750 毫秒周期提交一次一秒输入请求，关闭或卸载后停止继续提交。快速奔跑和关闭重力会在每个脚本周期重新应用，关闭、切换角色或卸载时恢复。无限呼吸按 PC 参考菜单周期设置水下时间上限，关闭或卸载时传入参考源码的关闭值。穿墙关闭菜单后使用 WASD 移动、空格/Ctrl 升降、Shift 三倍加速，方向跟随镜头；在载具中移动当前载具。菜单打开或游戏失去焦点时暂停移动。未确认语义和单位的延长憋气控制已移除。
- **人物生成**可输入 64 位游戏模型 key，也可按当前玩家的完整 64 位模型 key 克隆角色。程序查询目标版 Ped 模型条件，等待流送并在玩家前方创建。最多跟踪 8 个本工具返回的实体句柄，清理/卸载时只删除这些实体。目前没有 Ped 模型目录，PC 修改器的保镖关系与任务/武器管理尚未迁入。
- **属性**页面可分别设置露西亚、杰森的四项属性等级（0–100）、犯罪档案等级（0–3）和伴侣关系点数（0–100）。属性同时更新对应统计项；犯罪档案按步骤转换并回读等级确认；伴侣关系点数会同步对应等级。这些操作会改变角色进度。
- **通过库存交易增加现金**将输入金额作为增量，范围为 1–10,000,000，每批最多 100,000，等待读取到预期余额后才继续下一批。超时停止且不重复提交，已提交请求仍可能完成。
- **玩家 → 货币**支持向已有 BuckMe 账户入账、从 BuckMe 扣款和扣除随身现金。金额为 1–10,000,000 的整数，扣款要求所选账户余额充足。交易结果以状态栏的余额读回为准。
- **载具**页面提供只读速度/发动机状态、修复、自动维修（检查车身/发动机状态和轮胎）、燃油加满/清空/无限燃油、移除追踪器、进入最近载具、引擎开关/发动机健康值清零、清洁/最高脏污、单次及自动扶正、向上弹射、可调前向推进速度与停止、发动机动力/最高速度/转向调节、车灯模式/远光灯、门锁状态、打开/关闭/拆下车门、双闪和车内灯、手刹、烧胎、警报、安全带保护、爆胎/爆炸/灭火、标记为已拥有、隐身、关闭当前载具重力和 0–14 号自定义件切换，并在自定义件操作后读取状态确认。烧胎开启期间每 750 毫秒重应用，离车、换车和卸载时自动关闭。关闭重力会跟随当前载具重应用，离车、换车、关闭选项或卸载时恢复跟踪载具的重力。可启用“关闭菜单后显示速度表覆盖层”，菜单关闭后在游戏窗口底部显示车速和发动机状态；菜单开关键可在设置页更改。覆盖层开关和 mph/km/h 单位选择会保存在当前 Windows 用户的 gta6master 注册表设置中。最近载具操作选择 75 米内驾驶位空闲的最近车辆，每秒限一次，并读取当前载具确认进入结果。维修会逐个检查 8 个轮位，修复爆胎并回读状态。追踪器移除会确认部件消失并在等待期间有限重试。目标版锁定和热启动 Native 已分析。锁状态读取复用 setter 自身的专用动态池 accessor 并通过代码签名检查，实际效果仍待模拟器验证。请先进入需要操作的载具。
- 燃油加满、清空和无限燃油按参考 Lab 回调调用 SDK 未命名 wrapper `0x27AF2B2CB362AC7B(vehicle, float)`。当前没有燃油读回路径，界面只报告请求已发送，不显示为已确认的燃油改动。
- **载具资源**提供防弹轮胎、氮气套件与持续补充。氮气沿用游戏本身的操作，安装后查询部件确认；关闭、下车、换车和卸载时请求恢复原装部件，失败时停止自动安装。
- **车辆生成**内置 329 个候选车型，支持 24 个已有分类及“其他”、按显示名称或内部名搜索，并可复制当前载具车型或步行时复制最近载具。也可从 150 米范围内载具收集完整 64 位模型 key 到运行时列表。菜单可显式刷新游戏运行时车型目录，新发现的车型也能搜索和选择，暂归“其他”；该目录及名称尚待模拟器验证。筛选不会更换已选车型，点击前可查看“已选车型”。名称缺失时显示内部名或完整模型 key；目录不需要额外文件。在前方选择空地，设置 1–50 米距离后点击**在前方生成载具**。模型通过当前构建的有效性和载具类型检查、加载后提交一次请求，再检测目标附近的新载具。可选“进入刚生成的载具”，只有识别到唯一新车后才提交上车 Native，并读回当前载具确认。生成后解锁复用 setter 的专用 lock-record accessor 并进行状态读回，模拟器效果仍待验证。**停止等待**释放模型请求并停止观察，已经交给游戏的生成请求仍可能完成。复制车型不复制改装和损伤。329 为静态候选数，尚未逐车型实机验证；船艇、飞行器需合适场地，挂车和列车可能需要专用创建流程。
- **武器**页面可按名称搜索或按分类筛选，选中后可请求获取武器，菜单在确认入库后显示结果；也可装备当前角色已持有的所选武器，并读回确认当前装备。另提供参考 trainer 中的武器组合、按 5 秒间隔扫描并重新给予所列武器数最多的组合、按类型设置弹药、当前武器补弹、补满优选武器弹匣、自动补弹、分别控制无限弹药和无限弹匣、丢弃当前武器、移除所有弹药、隐藏携带武器和死亡时保留武器。
- **玩家 → 体力倍率**可设置 0 到 5 倍的消耗及恢复倍率，并可恢复原倍率。体力数值与生命值一起刷新。
- **无限体力**开关每 0.75 秒按参考 trainer 的最大体力参数为当前角色补满体力，角色切换后继续应用。关闭后停止周期补充，恢复正常消耗；**恢复体力**单次按钮仍然可用。
- **玩家 → 无限专注（不消耗）**阻止 Scarlett `1.0.2.1` 当前专注槽的扣减，不会补满当前值，也不会改变专注上限等级。取消勾选后恢复正常消耗。已完成静态核查及拦截测试，剧情模式效果尚待实机验证。
- **地图**页面提供标点传送/清除、标点移动至少 2 米时自动传送、撤销、前后/上下步进、手动坐标传送、朝向设置和地点收藏。可异步读取当前目标坐标填入坐标控件。输入名称保存当前位置及朝向，保存同名地点会更新原记录。选中地点可传送或删除。地点保存在 `%LOCALAPPDATA%\gta6master\locations.txt`，重新加载修改器后仍然保留。
- **传送加载流程**会跨多次脚本更新请求目标区域碰撞并检查就绪，然后应用位置和朝向。标点传送查询地面高度，收藏传送保留记录高度；支持取消、12 秒超时和切换角色/载具时停止，结束清理加载焦点并读取位置确认。成功传送后可以撤销一次，回到传送前同一角色及实体的位置。
- **世界**页面可设置小时和分钟、按整点前进或后退、选择六档预设时刻、保持所选时刻、跟随 Windows 系统时间、暂停/恢复游戏时钟、调整时钟速度、应用 0.1 到 1 倍慢动作，以及选择和持续保持游戏实际加载的天气。世界区域控件还可清理区域、扑灭附近火焰、维修、弹射或引爆半径内载具。附近载具操作复核池 slot 和实体句柄，每次最多处理 512 辆。风向角使用参考菜单的 0–6.28 弧度范围。暂停时钟使用目标 `PAUSE_CLOCK`/`_IS_CLOCK_PAUSED` Native 并读回状态，关闭或卸载时按快照所有权恢复。PC 修改器在睡眠阶段放行并重新冻结时钟的逻辑尚未迁入。未识别名称的天气通过 hash 区分。速度和天气均提供恢复原设置的按钮。
- **世界区域与效果**提供清除玩家周围区域和扑灭附近火焰操作，半径可设为 5–300 米；还可调节交通/行人密度、让随机行人逃离玩家、关闭随机警察/火车/船只生成、暂停游戏、启用 PC 参考菜单的 Blackout 开关、设置重力等级、请求随机天气或清除天气覆盖，在前方触发可选类型爆炸，调整/停止镜头震动、设置色彩滤镜强度、清除屏幕效果及切换电台。
- **脚本**页面加载本地 Lua 脚本。脚本可以创建自己的 ImGui 页签，并通过 `gta6master.native.invoke` 调用游戏 Native。通过 `gta6master.trainer` 可开关内置选项。发行包附带快捷操作、Native 调用、玩家坐标读取和开关选项示例。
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

### Lua 开关接口

`gta6master.trainer` 按名称开关菜单内置的开关选项，并执行菜单中的一次性操作（按钮），可在页面回调、周期任务和事件中使用。

| 接口 | 结果 |
| --- | --- |
| `list()` | 所有选项名称组成的数组 |
| `available(name)` | 选项所需的游戏接口存在时为 `true` |
| `enabled(name)` | 选项开启时为 `true` |
| `set(name, enabled, ...)` | 请求被接受时返回 `true`，否则返回 `nil, error`。锁定类选项可带参数（见下文） |
| `actions()` | 所有操作名称组成的数组 |
| `action_args(name)` | 操作的参数说明，例如 `"[radius 5-300, default 30]"` |
| `action_available(name)` | 操作当前可执行时为 `true` |
| `run(name, ...)` | 带参数执行操作：被接受时返回 `true`，否则返回 `nil, error` |
| `catalog(kind)` | 操作可接受的名称：`"weapons"`、`"ammo_types"`、`"weapon_collections"`、`"vehicles"`、`"locations"`、`"weather"` |
| `remove_tracker()`、`tracker_pending()` | “移除追踪器”按钮（也可用 `remove_tracker` 操作），以及移除是否仍在进行 |

```lua
local trainer = gta6master.trainer
gta6master.on_tick(1000, function()
    if trainer.available("never_wanted") then trainer.set("never_wanted", true) end
end)
trainer.set("hold_clock", true, 12, 0)                 -- 锁定在正午
trainer.run("spawn_vehicle", "current", 8, true)       -- 当前车型，8 米外，生成后上车
trainer.run("acquire_weapon", trainer.catalog("weapons")[1], 100)
```

多数选项和操作在游戏脚本线程生效，因此 `set` 和 `run` 只负责入队，游戏应用后 `enabled` 才会返回新状态，结果显示在菜单状态栏和日志中。与菜单相同，同一时间只执行一个排队的玩家操作：已有其他操作、传送、刷车或现金交易进行时，`set` 和 `run` 返回 `nil, error`，脚本可在之后的周期重试。请求的状态与当前状态相同时直接返回 `true`，不会入队，因此周期任务可以低成本地反复确认开关状态。开启选项或执行操作要求其可用，关闭选项则总会尝试。未知名称和无效参数返回 `nil, error`，不会执行任何操作。完整示例见 `examples/trainer_options.lua`。

| 分类 | 选项 |
| --- | --- |
| 玩家 | `invincibility`、`infinite_stamina`、`keep_vitals`、`disable_special_ability`、`one_shot_kill`、`teleport_gun`、`auto_walk`、`drunk_effect`、`first_person`、`fast_run`、`no_gravity`、`entity_no_gravity`、`no_ragdoll`、`invisible`、`infinite_breath`、`noclip`、`auto_heal`、`no_damage`、`freeze_position`、`no_collision`、`only_player_damage`、`infinite_focus` |
| 通缉 | `never_wanted`、`disable_wanted`、`everyone_ignore`、`police_ignore` |
| 传送 | `auto_waypoint` |
| 载具 | `auto_repair`、`vehicle_invincible`、`vehicle_invisible`、`bulletproof_tyres`、`nitro`、`infinite_fuel`、`auto_upright`、`vehicle_no_gravity` |
| 武器 | `keep_weapons_on_death`、`auto_refill_ammo`、`infinite_ammo_clip`、`infinite_ammo` |
| 世界 | `follow_system_clock`、`pause_clock`、`pause_game`、`blackout`、`random_peds_flee`、`traffic_density`、`pedestrian_density`、`ambient_density`、`random_police`、`random_trains`、`random_boats`、`hold_clock`、`hold_weather` |

`set("hold_clock", true, hour, minute)` 锁定指定时间，省略时间时锁定当前游戏时间。`set("hold_weather", true, weather)` 接受 `catalog("weather")` 中的名称或天气 hash。锁定开启时再次传入新参数即可修改锁定值。`infinite_focus` 由持有其 hook 的菜单线程应用，约 30 毫秒内生效。

| 分类 | 操作 |
| --- | --- |
| 传送 | `teleport_to_waypoint`、`undo_teleport`、`cancel_teleport`、`clear_waypoint`、`teleport_forward`、`teleport_up`、`teleport_down`、`teleport_to`、`set_heading`、`save_location`、`teleport_to_location`、`delete_location` |
| 武器 | `acquire_weapon`、`equip_weapon`、`set_ammo_by_type`、`give_weapon_collection`、`give_largest_weapon_collection`、`refill_current_weapon`、`fill_best_weapon_clip`、`drop_current_weapon`、`remove_all_ammo`、`hide_carried_weapons` |
| 世界 | `set_clock`、`clock_add_hours`、`set_clock_speed`、`restore_clock_speed`、`set_time_scale`、`restore_time_scale`、`set_traffic_density`、`set_pedestrian_density`、`set_weather`、`restore_weather`、`random_weather`、`clear_weather_override`、`set_wind_direction`、`set_gravity_level`、`clear_area`、`stop_fires`、`repair_nearby_vehicles`、`launch_nearby_vehicles`、`explode_nearby_vehicles`、`set_camera_shake`、`stop_camera_shake`、`set_timecycle_strength`、`clear_screen_effects`、`skip_radio_station`、`explosion_ahead` |
| 玩家 | `restore_health`、`restore_vitals`、`set_vital`、`set_max_health`、`set_health_recharge`、`set_opacity`、`clean_player`、`activate_special_ability`、`launch_upward`、`jump`、`suicide`、`extinguish_player`、`set_accuracy`、`set_sweat`、`set_move_rate`、`set_noclip_speed`、`refill_armour`、`clone_player`、`spawn_ped`、`delete_spawned_peds`、`restore_stamina`、`get_unstuck`、`bring_secondary_player`、`teleport_to_secondary_player`、`set_stamina_modifiers`、`reset_stamina_modifiers` |
| 通缉与进度 | `clear_wanted_level`、`set_wanted_level`、`set_max_wanted_level`、`add_cash`、`deposit_buckme`、`withdraw_buckme`、`remove_cash`、`set_attributes`、`set_criminal_record`、`set_relationship` |
| 载具 | `refresh_vehicle_catalog`、`collect_nearby_vehicle_models`、`spawn_vehicle`、`cancel_vehicle_spawn`、`repair_vehicle`、`burst_tyres`、`explode_vehicle`、`remove_tracker`、`unlock_vehicle`、`warp_into_nearest_vehicle`、`boost_vehicle`、`stop_vehicle`、`set_power_increase`、`set_max_speed`、`set_steer_bias`、`vehicle_engine`、`kill_engine`、`fill_fuel`、`empty_fuel`、`clean_vehicle`、`dirty_vehicle`、`upright_vehicle`、`launch_vehicle`、`mark_vehicle_owned`、`extinguish_vehicle`、`vehicle_handbrake`、`vehicle_burnout`、`vehicle_alarm`、`vehicle_seatbelt`、`vehicle_hazards`、`vehicle_interior_light`、`vehicle_fullbeam`、`set_vehicle_lights`、`set_door_lock`、`open_doors`、`close_doors`、`break_doors`、`toggle_extra` |

`action_args` 列出每个操作的参数和范围，与菜单滑块一致；可选参数使用菜单默认值。菜单的世界页面打开时，其密度滑块每帧都会重新设置倍率，覆盖 `set_traffic_density` 和 `set_pedestrian_density`。速度表叠加层以及刷车按钮旁的“生成后上车”和“解锁生成”复选框属于菜单设置而非游戏选项，请改用 `spawn_vehicle` 的参数。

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

本轮菜单对齐仅使用两个参考项目中的显式回调及 ScriptHook VI 对应 SDK wrapper 确定 Native 名称和参数，不使用 gta6master 本地 Native 分析数据库推断功能调用。Release 构建和菜单/加载器自动化测试通过。未进行游戏运行验证。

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
Copy-Item build/gta6master-release/examples/native_invoke.lua,build/gta6master-release/examples/position_probe.lua,build/gta6master-release/examples/trainer_options.lua build/gta6master-distribution/examples
Compress-Archive -Path build/gta6master-distribution/* -DestinationPath build/gta6master-x64.zip -Force
```

Dear ImGui 使用固定版本 `v1.92.6`，MinHook 使用固定版本 `v1.3.4`。下载归档 SHA-256 会在配置时校验。若根目录提供 `imgui-v1.92.6.tar.gz` 和 `minhook-v1.3.4.tar.gz` 则使用本地归档。发行包附带 MIT 项目许可证，以及 Dear ImGui、MinHook 和 Lua 的许可证。 [项目许可证](LICENSE)

CTest 使用独立的 Win32 测试宿主，验证注入、启动日志、菜单初始隐藏、标题拖动命中区域、控件区域、窗口显示与关闭、卸载日志和重新加载。Insert/Esc 需要在真实桌面中游戏获得焦点时验证。实机已验证加载器识别正确 runner、DLL 能进入本机游戏进程，文件日志包含 6818 个 Native handler 与 hook 初始化记录，VIctory 持续响应。

### Linux 编译检查（MinGW-w64 与 Wine）

`tools/mingw-check.sh` 在 Linux 上用 MinGW-w64 交叉编译到 `build-mingw/`。加上 `--smoke` 时还会运行单元测试，并在全新的 Wine 前缀中把 DLL 注入测试宿主，检查 Lua 冒烟测试、所有测试与示例脚本能否加载，以及 DLL 能否正常卸载。需要 CMake、`x86_64-w64-mingw32-gcc`，`--smoke` 还需要 Wine 和图形显示。

调用游戏代码统一经过 `fault_guard::run` 和 `fault_guard::guarded`（[故障保护](src/fault_guard.hpp)），它们捕获硬件异常，并先让 Windows 展开游戏的栈帧。MSVC 构建使用 `__try`/`__except`；GCC 没有 SEH 关键字，MinGW 构建改用一小段汇编跳板，其展开信息与 MSVC 生成的一样，指向 `__C_specific_handler` 和作用域表，因此过滤与展开行为相同。`gta6master_fault_guard_test` 对两种编译器都做验证，包括出错栈帧中的 `__finally` 清理会被执行。Wine 不能代替 Windows：MinGW 构建在用于游戏前应先在 Windows 上确认。两种编译器下受保护代码中的析构函数在出错时都不会执行（MSVC 使用 `/EHsc`），清理请放在受保护调用之后。
