# 菜单功能对照

比较对象为本地参考源码 `build/reference-gta6-menu-base`、`build/reference-scripthook-vi` 与 gta6master 当前菜单。功能名、参数及操作顺序只从参考项目的实际菜单回调和 SDK 包装中读取，不用 gta6master 本地 Native 分析表为接口命名或补参数。参考项目自身标记为 guess/experimental 的代码不作为已确认实现迁入。

两份参考菜单的实现有差异时，按具体来源分别记录，不把一方的参数或状态机套到另一方。Scarlett 专属内存结构不作为菜单功能对齐依据。

## 菜单功能覆盖

| 功能域 | 参考项目覆盖 | gta6master 当前覆盖 | 后续实现边界 |
| --- | --- | --- | --- |
| 玩家状态 | 无敌、生命/护甲/体力/呼吸、移动能力、警察状态和外观 | 组合无敌（保存/恢复 proofs 与可受伤状态）、生命/六项生命指标/最大生命/生命恢复倍率/不透明度设置/护甲/体力/呼吸/专注消耗锁定、醉酒效果、第一人称视角、血迹/湿润清理、特殊能力激活/禁用、自动向前行走、向上弹射、快速奔跑、PED 与 ENTITY 关闭重力、布娃娃、不能受伤、穿墙、通缉设置与读回、禁用通缉/警察忽略策略、双主角互相定位 | 玩家模型切换、持续超级跳和外观改动还需处理模型/游戏状态与实体生命周期 |
| 角色与 NPC | 换模型、服装、动画、克隆、保镖及群体行为 | 按 64 位模型 key 生成并跟踪本工具创建的 Ped、按当前玩家模型克隆 Ped，编辑角色属性和进度 | 换模型、服装、关系组和批量 NPC 管理依赖目标版注册表、模型池和清理事务，未确认前不提供通用按钮 |
| 载具 | 生成、改装、车库、传送、维修、特殊驾驶模式和性能调整 | 生成、运行时目录刷新、复制当前/最近车型、收集附近车型、进入最近载具、解锁、维修、自动维修（车身/发动机/轮胎状态检查）、燃油加满/清空/周期补充、清洁/最高脏污、发动机健康置零、自动扶正、追踪器、防爆胎、氮气、自定义件切换、隐身/无敌/关闭重力、车灯/远光灯/门锁/车门/拆门/双闪/车内灯/手刹/烧胎/警报/安全带控制、爆胎/爆炸/灭火/拥有人状态、动力/最高速度/转向调节、推进和发动机读数 | 车库和完整改装店需要目录 ABI、车型兼容性、异步回读与撤销机制；燃油控制沿用参考 Native 的未命名 hash 和明确参数，不解释内部字段 |
| 武器 | 武器/物品管理、装弹、射击效果、瞄准和弹道功能 | 武器获取、弹药数量、装备已持有武器、武器组合/扫描最大组合、按弹药类型设置、补弹、优选武器弹匣补满、自动补弹、无限弹药、无限弹匣、丢弃武器、清空弹药、隐藏武器、死亡时保留武器 | 瞄准和射击效果需要游戏输入/射击事件、镜头和渲染链，不能用普通 Native 菜单项替代 |
| 地图与世界 | 位置列表、安全传送、时间、天气、世界事件 | 标点传送/清除/变化时自动传送、撤销、收藏地点、坐标传送、前后/上下步进、朝向设置、设置/保持/暂停游戏时钟、跟随系统时间、整点加减/预设时刻、时钟速度/时间倍率、已加载天气/保持所选天气/随机天气/天气覆盖清除/风向、整局暂停/重力等级/Blackout、地图读数、交通/行人/环境密度、随机行人逃离、按半径清除区域/扑灭火焰/维修/弹射/引爆附近载具、禁用随机警察/火车/船只、前方爆炸 | 引擎流式坐标传送的 Native flag 在参考中标为 guess；附近行人批处理仍缺少目标枚举依据；自由相机、投影标记需要生命周期与渲染实现 |
| 画面与音频 | 镜头震动、色彩滤镜、屏幕效果、电台切换 | 镜头震动幅度/停止、色彩滤镜强度/清除屏幕效果、切换下一电台 | 参考菜单未提供独立滤镜预设或音频控制页面 |
| 扩展与调度 | ScriptHook VI 提供 Native SDK、脚本 tick、事件和插件界面；菜单基座提供按帧脚本更新 | Lua 5.4、自定义 GUI、循环任务、事件、Native invoke、菜单状态事件和可配置热键 | 继续保留游戏脚本线程调度、参数边界、队列上限与脚本错误隔离，不把渲染线程当作 Native 执行线程 |

## 尚未迁入的参考菜单条目

以下是源码中存在但当前菜单没有对应功能入口的主要项目。参考源码自身标为 guess/experimental、SDK wrapper 没有明确参数 ABI，或缺少目标版对象/资源生命周期证据的项目不以猜测实现。此表记录的是差异，不代表这些功能已覆盖。

| 功能域 | 尚未迁入项目 | 证据边界 |
| --- | --- | --- |
| 玩家能力 | 特殊能力充能、重置 | `VI_CHARGE_SPECIAL_ABILITY` 和 `VI_RESET_PLAYER_SPECIAL_ABILITY` 的 SDK wrapper 标为 `inferred-medium`，暂不接入。特殊能力激活和禁用的回调及参数布局照源码和 wrapper 迁入，wrapper confidence 标为 `guide`，运行语义未做游戏验证 |
| 角色 | 更换玩家模型 | 参考 trainer 明确将请求/加载/换模序列标为 guess，尚未迁入 |
| 载具与附近实体 | 附近行人控制 | 最近载具入口和载具清洗已存在。自动维修增加 SDK 明确的 `GET_VEHICLE_BODY_HEALTH` 检查，并结合项目现有轮胎与发动机状态检查，避开参考回调中与目标版 `0–1` 生命值范围不一致的 `900.0f` 阈值。附近载具维修、弹射和引爆复用了当前载具池读取器，并增加池代际/句柄存活检查和 512 实体上限。附近行人批处理依赖参考 SDK 的 `shvi::world_get_all(SHVI_ENTITY_PED, ...)`，当前独立 DLL 未集成 ScriptHook VI runtime API，PC 目标池读取器也没有已确认的 Ped 类型值，故暂不猜测枚举 |
| PS5 Lab 专属交互 | 爆炸弹、射线命中秒杀、射线传送、60 FPS 全局覆盖 | 射线命中秒杀和传送已按 Lab 调用路径使用 SDK 确认的射击检测/shape-test/结果 wrapper；爆炸弹因 `ADD_OWNED_EXPLOSION` wrapper confidence 为 `guide-order-conflict` 未迁入；60 FPS 全局覆盖未迁入 | 60 FPS 直接覆盖 PS5 映像内五个帧率相关全局并在关闭时恢复快照，地址不适用于当前 PC 目标 |
| 天气 | 雨量、风速 | 参考菜单源码直接标记为 guess，并记录无明显效果的读回结果，未作为确认功能迁入 |
| 交互与战斗 | 结束当前动作、瞄准辅助与射击渲染效果 | 结束当前动作在参考源码标为可能崩溃的 experimental；瞄准辅助和命中标记依赖参考项目的输入、相机与渲染链 |
| 时间控制 | PC 修改器睡眠阶段自动解除并重新冻结时钟 | 参考 PC 菜单行为不是独立 Native toggle，当前没有可复用的睡眠生命周期事件入口 |
| 传送 | 手动坐标的引擎流式传送与取消 | `START_PLAYER_TELEPORT` 的参考回调将六个 flag 标为 guess，未迁入；普通坐标、步进和朝向操作已迁入 |

## 本轮更新

- 玩家隐身改为参考 SDK 和 ScriptHook VI trainer 使用的 `SET_ENTITY_VISIBLE(entity, !enabled)` 调用。关闭开关时按参考语义设置为可见，不再用 `0x7CD027BC15860A21` 和组件偏移模拟该操作。gta6-menu-base 主菜单另有 `(entity, !enabled, false)` 的三参数路径，保留为来源差异记录。
- 禁止倒地改为参考 trainer 的 `SET_PED_CAN_RAGDOLL(ped, !enabled)`，去掉组件偏移捕获、直接写入和签名门控。
- 无限呼吸开关移除 Scarlett 专属组件计时器扫描，改为 PC 菜单明确调用、并由 SDK 确认签名的 `SET_PED_MAX_TIME_UNDERWATER(ped, enabled ? 100000.0f : -1.0f)`；每 interval 对当前 Ped 重应用，关闭/换角色/卸载时按参考关闭值复位。
- 玩家关闭重力改用参考 trainer 的 `SET_PED_GRAVITY(ped, !enabled)`，车辆关闭重力仍沿用参考 trainer 的 `SET_VEHICLE_GRAVITY(vehicle, !enabled)`。
- 玩家无敌以参考 trainer 的 `SET_ENTITY_INVINCIBLE` 为主体，并按 PC 参考菜单 `StepGod` 的实际回调扩展为组合流程：保存 `GET_ENTITY_PROOFS` 与 `GET_ENTITY_CAN_BE_DAMAGED`，启用时设 proofs 为 `0xFF`、禁止受伤并设置实体无敌，关闭、切换角色和卸载时恢复保存状态。移除额外的 player-level Native。
- 删除依赖 Scarlett proof-component 位映射的四个单类型防护开关。ScriptHook VI trainer 明确将该 bitset 映射标为 guess，PC 参考项目只提供上述整体 proofs 保存/设置/恢复流程。
- 恢复生命的上限查询改为参考 trainer 的 `GET_ENTITY_MAX_HEALTH(ped, false)`。
- 载具无敌改为参考 trainer 的组合调用，包括实体无敌、车辆强度、轮胎爆胎开关和可见损伤开关；按其 interval 周期重应用，关闭时执行参考源码写出的默认值。
- 载具推进改为参考 trainer 的 `SET_VEHICLE_FORWARD_SPEED(vehicle, speed, false)`，提供 5–150 m/s 控件，默认 40 m/s，并增加速度设为零的停止按钮。移除自写的速度向量增量和 90 m/s clamp 算法。
- 通缉操作按参考 trainer 的 `CLEAR_PLAYER_WANTED_LEVEL` 与 `VI_RAISE_PLAYER_WANTED_LEVEL` 顺序处理。设置等级先清除，再按 0–5 提升；永不通缉每个 interval 设上限为 0 并清除现有星级，关闭或卸载时恢复参考源码默认上限 5。
- 无限体力按参考 trainer 的 `_RESTORE_PED_STAMINA(ped, _GET_PED_MAX_STAMINA(ped))` 调用，并用相同 interval 周期重应用。
- 无限弹匣改为参考 trainer 的 `SET_PED_INFINITE_AMMO_CLIP(ped, enabled)` 回调；关闭、切换角色和卸载时对关联 Ped 发送关闭调用，删除原先读取/改写游戏内部弹药标志位的实现。
- 玩家页补入参考 trainer 的自动补满生命、不能受伤、冻结位置、无碰撞和仅受玩家伤害开关，调用顺序与开关参数沿用其菜单回调。
- 玩家页补入参考 trainer 的跳跃、自尽、灭火、准确度和汗液控制，范围和按钮参数直接对应菜单回调。
- 玩家页新增自动向前行走开关，按参考 trainer 默认 `reapplyMs = 750` 周期提交 `SIMULATE_PLAYER_INPUT_GAIT(GET_PLAYER_INDEX(), 1.0f, 1000, 0.0f, false, false)`。关闭或卸载后停止提交。
- 玩家页新增特殊能力激活按钮与禁用开关，分别照参考 trainer 调用 `_SPECIAL_ABILITY_SET_ACTIVATE(ped, 0)` 和 `_SPECIAL_ABILITY_SET_DISABLED(ped, 0, enabled)`。禁用状态按 750 毫秒周期重应用，切换角色、关闭和卸载时对旧 Ped 发送关闭值。
- Ped 生成页新增“克隆当前角色”，按参考 trainer 直接以 raw 64-bit `GET_ENTITY_MODEL(ped)` 结果作为模型 key，复用现有异步加载、类型校验、数量上限和卸载清理流程。这里不用 SDK 生成的 32-bit `Hash` 便捷 wrapper，避免丢失模型 key 高 32 位。
- 玩家页新增射线命中秒杀和射线传送开关，按 Lab 的射击检测、150 米 shape-test、八帧结果等待及命中实体/位置处理顺序实现，Native 调用使用 SDK 中 corroborated 的 wrappers。爆炸弹未迁入，因为其 `ADD_OWNED_EXPLOSION` wrapper 标注为 `guide-order-conflict`。
- 载具生成器的“复制车型”在车内取当前车型，步行时改用参考 trainer 的 100 米范围最近载具筛选，沿用当前目标版池读取器并按距离排序。
- 载具生成器新增“收集附近载具车型”，按参考 trainer 的 150 米范围枚举当前车辆并读取完整 64 位模型 key，去重后追加到运行时车型列表。
- 载具页新增加满、清空和无限燃油开关，复用 gta6-menu-base Lab 回调的未命名 `0x27AF2B2CB362AC7B(vehicle, float)`。一次性操作分别传 `1.0` 和 `0.0`，无限模式每 30 个脚本 tick 传 `1.0`，保留 SDK 中的未命名 hash，不为该 Native 补名称。
- 载具页新增设为最高脏污操作，按 gta6-menu-base Lab 回调调用 SDK 已命名的 `SET_VEHICLE_DIRT_LEVEL(vehicle, 1.0f)`。
- 载具页新增“摧毁发动机”操作，照 Lab 回调调用 SDK 已命名的 `SET_VEHICLE_ENGINE_HEALTH(vehicle, 0.0f)`。
- 载具页新增自动扶正开关，每 30 个脚本 tick 调用 SDK corroborated `IS_ENTITY_UPSIDEDOWN(vehicle)`，倒置时按 Lab 回调调用 `SET_VEHICLE_ON_GROUND_PROPERLY(vehicle, true, 0, false)`。
- 载具维修增加参考回调中的发动机、车身和油箱健康设置，均按源码指定 `1.0f` 执行。
- 载具维修增加 Lab 回调的 `SET_VEHICLE_UNDRIVEABLE(vehicle, false)` 复位，避免维修后车辆仍保持不可驾驶状态。
- 载具页新增扑灭当前载具火焰操作，按参考回调执行 `STOP_ENTITY_FIRE(vehicle, false, true)`。
- 载具“扶正”操作改为参考 trainer 的 `SET_VEHICLE_ON_GROUND_PROPERLY(vehicle, true, 0, false)` 并按其 bool 返回值报告执行结果；新增载具向上弹射，使用参考回调的 `SET_ENTITY_VELOCITY(vehicle, {0, 0, 25})`。
- 载具灯光区域新增门锁状态选择（参考回调的 `0–4` 状态值）和远光灯开关，分别调用 `SET_VEHICLE_DOORS_LOCKED(vehicle, status)` 与 `SET_VEHICLE_FULLBEAM(vehicle, enabled)`。
- 载具页新增参考 trainer 中的全部轮胎爆胎（轮位 `0–7`）和当前载具爆炸操作；维修流程也调整为检查并修复参考回调覆盖的 8 个轮位。
- 载具页补入参考 trainer 的载具隐身开关；按其 interval 语义重应用，换车、下车或卸载时恢复已跟踪载具可见。
- 载具页补入参考 trainer 的动力增强（0.5–10）、最高速度（5–300 m/s）和转向偏置（−1–1）控件，范围直接取自参考回调。
- 载具页补入参考 trainer 的“标记为已拥有且非被盗”操作，按其顺序分别调用 `SET_VEHICLE_HAS_BEEN_OWNED_BY_PLAYER(vehicle, true)` 和 `SET_VEHICLE_IS_STOLEN(vehicle, false)`。
- 载具页新增拆下全部车门操作，按参考回调遍历 0–5 并调用 `SET_VEHICLE_DOOR_BROKEN(vehicle, door, false)`。武器页新增隐藏携带武器按钮，调用参考回调指定的 `_HIDE_PED_WEAPONS(ped, 2, true)`。
- 世界页新增清除玩家周围区域与扑灭范围内火焰操作，半径范围 5–300 米直接取自参考 trainer 控件，`CLEAR_AREA` 的 flag `0x0B5C0583` 沿用其回调。
- 世界页新增附近载具维修与弹射，半径范围沿用参考 trainer 的 5–300 米控件，分别照回调调用 `SET_VEHICLE_FIXED(vehicle)` 和 `SET_ENTITY_VELOCITY(vehicle, {0, 0, 25})`。枚举沿用项目已有车辆池读取器，复核池身份和 slot 状态，最多处理 512 个引用。维修包含玩家当前载具，弹射跳过玩家当前载具。
- 世界页新增附近载具引爆，按参考回调调用 `EXPLODE_VEHICLE(vehicle, true, false, nullEntity)`，使用相同半径枚举并跳过玩家当前载具。
- 世界页新增随机警察、火车、船只生成开关，按参考 trainer `Hold::Interval` 回调对三项 `SET_*` Native 传入 `!enabled`，关闭或卸载时恢复 `true`。
- 世界页新增前方爆炸，按参考回调取玩家位置与前向向量，在前方 12 米提交爆炸，并照抄爆炸缩放、可听/可见和镜头震动参数。
- 世界页新增交通密度、行人/场景密度和环境行人密度控件，按参考 `Hold::Frame` 回调逐帧重应用选定倍率；关闭或卸载后不再提交帧级 Native。
- 世界页新增逐帧“所有随机行人逃离玩家”开关，调用参考回调中的 `SET_ALL_RANDOM_PEDS_FLEE_THIS_FRAME(currentPed)`。
- 世界页新增随机天气、清除覆盖/持久天气状态及四档重力等级操作，调用按参考 trainer 的参数值与执行顺序实现。
- 世界页新增整局暂停开关，按参考 trainer 的 `SET_GAME_PAUSED(toggle)` 回调执行，卸载时请求解除暂停。
- 世界页新增“跟随系统时间”周期开关和风向角控件，分别按参考 trainer 回调调用 `SET_CLOCK_TIME(hour, minute, second, false)` 与 `SET_WIND_DIRECTION(direction)`。系统时间同步周期和 trainer 默认 interval 一致，均为 750 毫秒。风向范围 `0–6.28` 弧度取自参考菜单，SDK wrapper confidence 为 `inferred-medium`。
- 时钟保持回读与重应用周期由 250 毫秒改为参考 trainer 默认 interval 的 750 毫秒。
- 地图页新增清除标点、前后/上下步进、手动坐标传送、异步读取当前目标坐标及朝向设置。参数范围和 `SET_ENTITY_COORDS` 调用 flags 取自参考 trainer，朝向角按参考回调从度数转换成弧度。
- 地图页新增自动标点传送开关，按 Lab 的坐标变化条件监视活动标点；标点相对上次处理位置变化达到 2 米且当前传送事务空闲时，复用已有 waypoint 安全传送状态机。关闭开关或卸载时停止监视。
- 时钟设置修正为参考 trainer 使用的 `SET_CLOCK_TIME(hour, minute, second, false)` 参数，并补入整点加减和六档预设时间。
- 世界页新增保持所选天气开关，按参考 trainer 的 `Hold::Interval` 周期调用 `SET_WEATHER_TYPE(hash, true, true, false, 0.0f, false, true)`；关闭随机天气、清除天气覆盖或卸载时停止保持。
- 保持天气开启时，选择项变化或游戏加载的天气列表使原选项失效，会将周期重应用目标同步到当前有效选择。
- 世界页新增 PC 参考菜单中的 Blackout 开关，按该源码调用并由 ScriptHook VI SDK wrapper 标注为 `_DISABLE_FAR_ARTIFICIAL_LIGHTS(toggle)`，卸载时恢复关闭值。
- 世界页新增参考 trainer 的镜头震动幅度、停止镜头震动、色彩滤镜强度、清除屏幕效果和切换下一电台控件，参数和值域照菜单回调实现。
- 武器页新增参考 trainer 的“保持当前武器弹药充足”周期操作，按其 interval 语义重复调用 `_REFILL_AMMO_IN_CURRENT_PED_WEAPON(ped)`，关闭或卸载后停止调度。
- 武器页新增参考 trainer 的优选武器弹匣补满操作，沿用 `GET_BEST_PED_WEAPON(ped, false, true)`、`GET_MAX_AMMO_IN_CLIP` 和 `SET_AMMO_IN_CLIP` 的源码调用顺序。
- 武器页新增参考 trainer 的丢弃当前武器与移除全部弹药操作，沿用其完整回调参数。
- 武器页新增参考 trainer 的武器组合选择和按弹药类型设置控件，表项与 hash 直接复制参考项目随附的 trainer 数据文件，Native 参数按回调及 SDK wrapper 提供的顺序传入。按类型设置范围为 0–9999，保留参考 Native 本身只增不减、按类型上限截断的行为。
- 武器页新增按参考 trainer 扫描每个武器组合、以 5 秒间隔读取所列武器持有数并最终重新给予最大组合的流程；扫描使用参考源码中的 `kWeaponCollections` 与 `kWeapons` 表。
- 武器页新增死亡时保留武器开关，按参考 `Hold::Interval` 回调发送 `SET_PED_DROPS_WEAPONS_WHEN_DEAD(ped, 0, !enabled)`；角色切换、关闭和卸载时恢复允许掉落。
- 武器页新增 PC 参考菜单的独立无限弹药开关，按其回调调用 SDK 中未命名但签名明确的 `_0xB97496400434A90C(ped, enabled)`，与无限弹匣 Native 分开跟踪和清理。

- 玩家页新增当前通缉等级读回。界面每 500 毫秒提交一次异步查询，在脚本线程读取 `GET_PLAYER_WANTED_LEVEL`，缓存最多 2 秒；无效 Ped 或越界结果不显示为有效等级。
- 玩家页新增最大生命设置，复现参考 trainer 的 100–10000 范围与操作顺序：先 `SET_PED_MAX_HEALTH`，再以相同值调用 `SET_ENTITY_HEALTH`。
- 玩家页新增禁用通缉系统、所有人忽略玩家、警察忽略玩家三个参考 trainer 周期开关；角色切换和卸载时对旧 Ped 提交关闭值。
- 玩家页新增生命恢复倍率设置，调用顺序与参数范围沿用参考 trainer 的 `SET_PLAYER_HEALTH_RECHARGE_MULTIPLIER(GET_PLAYER_INDEX(), value)`，范围 0–20。
- 玩家页新增不透明度设置，按参考 trainer 的 `SET_ENTITY_ALPHA(ped, alpha, false)` 调用，范围为 0–255。
- 玩家页新增参考 trainer 的六项 vital 操作，包括恢复全部、按区间维持全满，以及以最大值比例设置所选 index；index `0–5` 和 Native 参数顺序沿用菜单回调与 SDK wrapper。
- 玩家页新增双主角互相定位操作，分别按参考 trainer 获取 secondary player ped 并使用其坐标/前向向量与 `SET_ENTITY_COORDS` 回调参数；Bring 使用共用的 `spawn.distance` 1–50 米值，Teleport 按来源读取 secondary ped 的坐标并拒绝 `z > 2000` 的离图位置。
- 玩家页新增 PC 参考菜单的醉酒效果开关，按源码顺序停止/启动镜头震动并调用 SDK wrapper `_SET_PED_DRUNKNESS(ped, enabled, 1.0f)`；切换角色、关闭和卸载时向关联角色发送关闭值。
- 玩家页新增 PC 参考菜单的第一人称视角开关，限制为步行时启用，并复用源码直接调用的 `_0xF800DCFF50A3EC2B(bool)`；关闭或卸载时发送 `false`。
- 玩家页新增的 PC 参考菜单 focus 数值周期写入实现已替换为目标版签名校验 hook。新开关只将匹配 Focus meter 的负向变化量设为零，正向变化仍沿用游戏原逻辑；关闭和卸载时恢复原入口。该 hook 来自单独的 Scarlett 1.0.2.1 静态分析，不是参考菜单 Native 回调的逐项迁移；剧情模式效果仍待运行验证。
- 玩家页新增独立的实体重力开关，对应参考 trainer 的 `SET_ENTITY_HAS_GRAVITY(entity, !enabled)`，与 `SET_PED_GRAVITY` 开关分别显示并分别跟踪清理。
- 菜单绘制按标签页拆为独立方法，领域功能仍由现有功能模块负责。
- Native 调用上下文拒绝超过 32 个参数槽的请求，handler 表读取与更新受读写锁保护，游戏动作队列限制长度和单帧处理量。
- 删除未经目标版语义确认的延长憋气控件和车辆标量补给调用，并同步菜单、说明和分析文档。
- 武器页新增装备所选武器。操作先确认当前角色持有该武器，再调用装备 Native 并读取当前装备核实；无法确认时会尝试恢复此前装备的武器。
- 设置页可分别指定两个菜单开关键和标点传送键，拒绝重复分配并为当前 Windows 用户保存设置。
- 玩家页新增清除血迹和湿润状态操作，在游戏脚本线程调用对应 Native。
- 玩家页新增快速奔跑倍率控制。开关启用时在脚本 tick 应用倍率，角色变化时重置旧角色并对新角色继续应用，关闭及卸载时恢复 1.0。
- 载具页新增 Extra 0–14 切换。每次先读取目标自定义件状态，提交反向设置后立即回读确认。
- 载具页新增车灯模式、车门开/关、双闪和车内灯操作，调用在游戏脚本线程排队执行。
- 载具页新增手刹、烧胎、警报和安全带显式开/关操作，各自按 Native 可用性启用并在游戏脚本线程执行。烧胎按参考菜单每 750 毫秒重应用，并在离车、换车及卸载时关闭旧载具状态。
- 玩家页向上弹射改为参考 trainer 的 Ped 操作，调用 `SET_ENTITY_VELOCITY(ped, {0, 0, 18})`。载具页的弹射仍使用参考 trainer 的 25 m/s 垂直速度；不再调用签名与 SDK wrapper 类型冲突的 `GET_ENTITY_SPEED_VECTOR`。
- 玩家页新增关闭重力开关。每个脚本 tick 对当前角色重应用，切换角色时恢复旧实体，关闭或卸载时恢复重力。
- 载具页新增关闭重力开关。每个脚本 tick 对当前载具重应用，下车或换车时恢复旧车，关闭或卸载时恢复重力。

## gta6master 有、参考菜单没有的项目

本表按两个参考仓库实际提供给用户的菜单功能比较。Native 数据库中存在某个接口、日志里能执行一次探测，或底层框架允许开发者自行编写代码，都不视为参考菜单已经提供该功能。

| gta6master 菜单功能 | 参考菜单中的相近功能 | 差异 |
| --- | --- | --- |
| Lua 5.4 用户脚本运行时，可注册自定义 ImGui 页签、周期任务和菜单事件 | ScriptHook VI 提供 C++ 插件、tick/fiber 和菜单 SDK；PS5 菜单基座以 C++ 模块提供按帧更新 | 两个参考菜单都没有内置 Lua 5.4 用户脚本运行时及 Lua 自定义页签 API |
| Lua 脚本按 hash 和类型签名异步调用 Native，并通过 Lua 内存接口读写游戏进程 | ScriptHook VI 提供静态类型 Native SDK；PS5 菜单基座由 C++ 直接调用 Native 和游戏内部函数 | 参考项目可由 C++ 插件作者扩展调用，但菜单没有向用户脚本暴露这套 Lua invoke/memory API |
| Lucia/Jason 属性等级、犯罪档案等级和伴侣关系点数的专用进度编辑页 | 参考菜单有角色切换、NPC 关系行为和通用 Native/Inventory 数据 | 参考菜单源码没有提供这三类进度字段的成组编辑控件；Native 列表中的单项接口不计为菜单功能 |
| 玩家页持续显示当前通缉等级的异步读回值 | 参考菜单提供清除、设置、最高等级和永不通缉；ScriptHook VI 也可在诊断日志中探测 wanted level | 参考菜单没有在玩家功能页持续展示当前星级的读数控件 |

## 静态迁移与自动化验证边界

本次迁移只依据两个参考项目的菜单回调与对应 SDK wrapper，不通过 gta6master 本地 Native 分析数据库补全接口，也不将参考项目标记为 guess/experimental 的代码当作确认行为。自动化验证覆盖编译、菜单加载/卸载、GUI loader 与 Native 调用上下文边界，不启动 Victory 或游戏，因此不宣称运行效果已确认。

## 剩余差异的工作量估计

以下是尚未迁移功能的实现工作量粗估，包含按参考源码核对、实现、静态审查和自动化构建测试，不包含游戏运行验证。

| 阶段 | 覆盖范围 | 估计工作量 | 完成条件 |
| --- | --- | --- | --- |
| 菜单基础补齐 | 参考菜单中仍有明确回调和 SDK 签名、且当前缺少的玩家/载具/武器操作 | 3–7 个工作日 | 每项有引用源码与 SDK 证据、参数范围/顺序对照、实体切换与清理审查、Release 构建和自动化测试 |
| 内容型功能 | 动画目录与播放、载具改装目录/单项事务、NPC 模型与基础管理 | 2–4 周 | 明确 ABI 与资源生命周期，异步操作可取消，状态能读回，卸载有清理路径，模块通过自动化测试 |
| 画面与交互系统 | 人物/世界 ESP、自由相机、瞄准/射击扩展、群体世界事件 | 4–8 周以上 | 完成相机、对象引用和渲染接口的静态证据审查，完成可自动化的性能、边界与退出清理测试 |

按参考仓库的主要菜单能力做源码驱动迁移，预计约 **6–12 周**。逐项覆盖其中所有小游戏、实验功能和平台特有行为，需要更长周期，部分项目可能没有 Scarlett 等价接口。当前 Release 和 CTest 验证菜单加载、卸载及 Native 参数边界，不构成游戏运行效果验证。

动画是内容型阶段的一个明确依赖点。Scarlett 的 `TASK_PLAY_ANIM` wrapper 接收指向游戏堆内描述结构的指针，并检查地址范围；PS5 参考实现自行组装的描述结构不能直接当作 Scarlett ABI。开始动画菜单前需要从目标 worker 确认描述结构字段、播放状态查询和停止/字典释放路径。
