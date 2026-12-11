# Scarlett 1.0.2.1：角色健身等级与饥饿

**结论：**目标是让 Trainer 在游戏内分别设置露西亚、杰森的力量（Strength）、有氧（Cardio）、专注（Focus）健身等级，并控制各自的饥饿状态。已定位健身统计的更新方向和存档字段线索，但未验证目标版本的实时读写入口；饥饿也未验证。本次只记录证据，未启动游戏、修改玩法或访问用户存档。

## 目标版本与本地证据

- **现有菜单不是健身编辑器。**[属性页](../src/app.cpp#L1074-L1098)按角色设置生命、耐力、近战、专注四项上限及犯罪档案，关系点数为共享项。[提交逻辑](../src/player_progress.cpp#L156-L173)把四项钳制到 `0–100` 并写等级和对应统计，不写健身体能记录。[战斗专注锁](focus-and-weapon-customization-scarlett.md#L16-L21)只阻止专注槽消耗，不等于调健身专注等级。
- **Scarlett 静态反汇编。**目标映像 `game_scarlett_master.exe`，PE 时间戳 [`0x6AF783D4`](../src/native_invoker.cpp#L27-L30)，[SHA-256](native-analysis-scarlett-1.0.2.1.md#L1-L3) `e95020b2fa4a721db3df59fdecf75621730ac559d8835252f6c3b658d5a08993`。下列地址是该映像的 RVA，不是可直接使用的运行时地址。
- **统计链：**`0x05730D20` 构造两个角色统计作用域：露西亚 `0xB3634B85`、杰森 `0x25350E5C`。`CurrentLevel` 类型键 `0x29BF0DEE` 的项目为 `muscle 0xBA36579A`、`cardio 0x151FA137`、`focus 0xE391E9E5`。`0x03316210` 初始化统计键；`0x033162E0` 把传入事件的等级写入 `CurrentLevel`，并可更新升、降级计数。证据方向是**事件 → 统计**，不证明反写统计会改变实际健身等级。
- **存档结构：**三个嵌套字段哈希在 Xbox `.data` 各出现一对，相差 `0x5B0`：力量 `0x2C4379F2` 位于 `0x06955877 / 0x06955E27`，有氧 `0x381BD0AE` 位于 `0x069558FB / 0x06955EAB`，专注 `0xD3DE8C6B` 位于 `0x0695597F / 0x06955F2F`。两个 schema 解析例程 `0x05A71130`、`0x059FB830` 调用 `0x00C884B0` 注册元数据；这些位置不是玩家对象，成对出现也不是角色归属或实时写入的证据。字段语义与下列存档编辑器源码一致。

## 外部一手证据

- **健身通知不是 setter。**公开 PS5 反编译脚本[先修改健身记录、后发事件](https://github.com/Kieron-Austin/GTA6-Decompiled-Scripts/blob/65fc5aa9a23cd75c3e4c6b5c67b35124573bac13/prog8_17ca1d94.c#L431416-L431441)；[另一处](https://github.com/Kieron-Austin/GTA6-Decompiled-Scripts/blob/65fc5aa9a23cd75c3e4c6b5c67b35124573bac13/prog8_17ca1d94.c#L501144-L501150)读取已有健身值，再调用 `0xEBAF6C9480F85AE3(角色, 项目, 等级)`。[Scarlett 同哈希](native-handlers-scarlett-1.0.2.1.tsv#L2589)的静态路径 `0x04463B50 → 0x0447CC90 → 0x03336210 → 0x03336240 → 0x0332DA60` 填充事件并由 `0x01158AD0` 分发；不是写入脚本健身记录的入口。
- [Save Garage v1.50.0 的 `engine/levels.py`](https://github.com/NotHGM/save-garage/blob/v1.50.0/engine/levels.py)区分每位角色的 `ScriptCharacterPhysique` 等级／进度和派生的 `CurrentLevel` 统计。[ShujiJaeger 的 PS5 同槽实测](https://github.com/HelloMoon-1/save-garage/issues/4)显示只改统计，读档后游戏仍显示原等级。编辑器同步并回读两份记录，等级变化时清该级积分，并校正不匹配的力量进度。无法识别布局或缺少预期统计行时拒写，写后回读不一致则报错。它接受的**存档原始整数**为露西亚力量 `0–4`、杰森 `0–3`，两人的有氧和专注均 `0–3`（显示级数从 1 开始）。杰森的限制来自写入显示 5 级后卡住的报告，是编辑器的保护上限，不是 Scarlett 运行时上限。
- [LotteWS 的 PR #120](https://github.com/NotHGM/save-garage/pull/120)记录在零售 Xbox Series X 载入修改过的约 53% 剧情档，游戏内验证力量 5 级、有氧与专注各 4 级。报告未注明角色、PE 指纹或跨次读档结果；这是存档编辑的证据，不证明本项目能在游戏内实时修改，也不支持放宽杰森的保护上限。
- **饥饿与疲倦：**[PC 记录](pc-modifier-review.md#L269-L273)提供逐角色续期「刚吃过／刚睡过」的线索，不能把 PC 周期或字段移植到 Xbox。GeeOhGee 的 [PS5 初版投稿 #333](https://github.com/TeeKay87/HEN-Cheats-Collection/issues/333)所附 `PPSA38500_01.002.001.json` 列有 `No Hunger`、`Never Tired`，两项均标明适用杰森与露西亚；作者在 [#337](https://github.com/TeeKay87/HEN-Cheats-Collection/issues/337)说明开着仍出现饥饿提示，撤下两项，[Update2 #340](https://github.com/TeeKay87/HEN-Cheats-Collection/issues/340)仍未收录。这不是可移植实现：Scarlett 的计时单位、角色归属和运行时读写入口均未验证。

## 最小验证

仅在本地一次性测试档的同一槽位做前后对照，或在本地运行时只读观察两名角色。每次只改变一名角色的一项等级，记录游戏显示、健身记录与统计是否同步，另一名角色是否不变，并切换角色、重新读档复核。饥饿先分别对照进食前后与自然消耗，确认计时单位和归属后，再验证可读回的运行时写入。不碰原始档，不做云上传。
