# GTAVI Master

English | [简体中文](README.zh-CN.md)

gta6master is an open-source GTA VI single-player trainer for Windows x64. The current Native runtime targets Scarlett `1.0.2.1` under VIctory. The loader attaches the accompanying `gta6master.dll` to the VIctory runner that owns the selected game window. The trainer draws its menu in a separate Win32/D3D11 window alongside VIctory's F1 and F3 panels.

## Running the trainer

The archive includes a Chinese quick-start guide covering player controls, language selection, updates, and troubleshooting. [Usage guide](使用说明.txt)

1. Start VIctory and enter Story Mode. Run `gta6master.exe` with `gta6master.dll` in the same folder.
2. Select the game window and click **Inject DLL**. If you have multiple windows, use the title and PID to select the right one.
3. Return to the game and press **F5** or **Insert** to open the menu. Drag the title bar to move it. The **Settings** tab lets you rebind the two menu keys and waypoint teleport key. **Esc** closes the menu.
4. To unload the trainer while VIctory keeps running, select the loaded instance and click **Unload DLL**.

The loader refreshes every 2.5 seconds. Click **Refresh** to update the list immediately. The loader identifies VIctory by the runner executable name, so window titles such as `Americas | VIctory` work with the expected executable name.

The CLI provides the same operations.

```powershell
.\gta6master-cli.exe list
.\gta6master-cli.exe attach <PID>
.\gta6master-cli.exe detach <PID>
```

## Interface language

In the loader, use **Language** (中文界面为 **语言**) to select **System default**, **English**, or **简体中文**. The loader updates immediately and saves the selection for your Windows account. The in-game menu applies it the next time you open the menu.

**System default** follows the Windows display language and falls back to English for unsupported languages. The in-game menu also falls back to English if neither Microsoft YaHei nor SimSun is available. The language setting covers the built-in interface. Command-line output, diagnostic details, and Lua script text appear in their original language.

The translation catalog stores both languages for each built-in string. Keep format placeholders and the ImGui identifier after `###` consistent across translations. [Translation catalog](src/translations.inc)

## Features

User feedback (2026-11-30): health and vehicle spawning work. The vehicle repair, tracker removal, and teleport undo added in this pass still need in-game testing.

- **Session** displays the game process ID and log file path.
- **Logs** shows recent runtime messages.
- **Player** provides invincibility, stamina restoration and unlimited stamina, clearing the wanted level, setting the maximum wanted level, an upward launch that preserves horizontal speed, and teleporting to an active map waypoint. The launch affects the player on foot or the occupied vehicle. Teleport moves the player's current vehicle when occupied and the player when on foot. Native calls run on the game's script thread.
- **Set cash** on the **Player** tab sets the current player's cash balance to the entered nonnegative integer. The operation resolves the cash item from the current inventory on the game script thread and reads the amount back after writing it. A failure appears in the status and log.
- **Wanted level** displays the current level read back asynchronously from the game and can set levels 0–6, clear stars, change the maximum level or enable never wanted. Native queries run on the game script thread.
- **Health** on the **Player** tab shows the current and maximum health while the tab is open. **Restore health** uses the current maximum and reads health back after applying it.
- **Player protection and movement** provides six-part armour refill, blood/wetness cleanup, fast run with a 0.2x–5x movement-rate control, no gravity, prevent ragdoll, anti-grab protection, invisibility, infinite breath and noclip. Fast run and no gravity reapply each script tick and reset when disabled, the character changes or the DLL unloads. Anti-grab reports success only after its requested flags pass readback. It stops after three incomplete reads and restores only bits it added. Infinite breath requests the game's air refill when the underwater timer rises and verifies the timer readback. Three consecutive failures stop the feature. Close the menu for noclip movement: WASD, Space/Ctrl up/down, Shift for triple speed. It follows the camera and moves the occupied vehicle when applicable; movement pauses when the menu is open or the game loses focus. The extended-breath control was removed because the target's units and valid range remain unconfirmed.
- **Ped spawning** accepts a 64-bit game model key, checks the target's Ped-model predicate, waits for streaming, and creates the Ped ahead of the player. It tracks up to eight returned entity handles and only deletes those handles during cleanup or unload. A Ped model catalogue is not included. The PC DLL's bodyguard relationships and task/loadout management are not included.
- **Attributes** applies four attribute ranks (0–100) for Lucia or Jason, criminal record levels (0–3), and relationship points (0–100). Ranks update the paired statistics; criminal records use staged transitions and confirm the resulting game level. Relationship changes also synchronize the grade. These controls affect character progress.
- **Add cash through inventory transaction** adds the entered amount (1–10,000,000) through game-owned reward requests in batches of at most 100,000. Each batch waits for the expected balance before continuing. A timeout stops processing without resubmitting; a request already sent can still complete. The existing **Set cash** button continues to set a target balance directly.
- **Vehicle** shows read-only speed and engine condition, and provides repair, automatic repair, tracker removal, current-vehicle unlocking, engine start/stop, cleaning, uprighting, headlight modes, opening and closing doors, hazard and interior lights, handbrake, burnout, alarm and seatbelt controls, toggling vehicle extras 0–14 with immediate readback, and switching off gravity for the current vehicle. Burnout is reapplied every 750 ms and is stopped when leaving or changing vehicles or unloading. Enable the speedometer overlay in the vehicle tab to keep a compact speed and engine-condition panel visible after closing the menu. The menu toggle keys can be changed in Settings. The overlay choice and mph/km/h unit are saved for the current Windows user. Repair checks six tyre states, fixes burst tyres and reads them back. Tracker removal checks the installed part, removable flag, and post-request component state with a bounded retry count. Unlock checks the door-lock state and hotwire flags after submitting changes. Enter the vehicle before using these actions.
- **Vehicle resources** provides bulletproof tyres and a nitro kit with continuous refill. Nitro uses the game's existing controls; installation is confirmed by reading the fitted part. Leaving/changing vehicles, disabling the switch or unloading requests restoration of the original part. No replacement is repeatedly queued after a failure.
- **Vehicle spawning** embeds 329 candidate models with 24 established categories plus Other, case-insensitive display/internal-name search, and copying the occupied vehicle's model. Filtering preserves the selection; check **Selected** before spawning. Missing display names use internal names, and no external catalog file is required. Select an open space 5–30 metres ahead and click **Spawn vehicle ahead**. The game checks model validity and vehicle type, then loads the model before submitting one creation request and observing new matching vehicles nearby. Optional **Enter the spawned vehicle** and **Spawn unlocked** settings run only after a unique new vehicle is identified and read back the driver seat, door-lock state, and hotwire flags. **Stop waiting** releases the model request and stops observation; an accepted creation request may still complete. Copying a model does not copy modifications or damage. The 329 entries have not each been verified in-game; boats and aircraft need suitable locations, and trailers/trains may need a separate creation flow.
- **Weapons** lets you search by name or filter by category, request a weapon for the current character, and equip a selected weapon the character already owns. Equip checks ownership and reads the active weapon back. Ammo refill acts on the equipped weapon, and infinite ammo clip has its own switch.
- **Stamina multipliers** on **Player** controls depletion and recharge from 0x to 5x. Current stamina is displayed alongside health. Use **Restore original multipliers** to undo the override.
- **Unlimited stamina** reapplies the game's stamina-full Native every 0.5 seconds to the current character. Turning it off stops the periodic refills so stamina drains normally again.
- **Player → No Focus drain** stops negative updates to the current Focus meter on Scarlett `1.0.2.1`. It does not refill Focus or change the maximum Focus rank. Turn it off to resume normal consumption. Static analysis and a hook test cover this implementation; Story Mode behavior still needs in-game confirmation.
- **Map** provides waypoint teleportation and named saved locations. Saving the same name updates its position and heading. Select a location to return to it or delete it. Locations are stored at `%LOCALAPPDATA%\gta6master\locations.txt` and shared between trainer sessions.
- **Teleport loading** requests destination collision over several script updates, checks readiness and then applies coordinates and heading. Waypoints query ground height; saved locations keep their recorded height. Teleport can be cancelled, times out after 12 seconds, and stops on a character/vehicle change. Completion clears the streaming focus and checks the resulting coordinates. **Undo last teleport** returns the same character and entity to the position and heading saved before the last successful teleport.
- **World** provides hour/minute controls, selected-time hold, direct game-clock pause, clock-speed adjustment, slow motion from 0.1x to 1x, and weather selection from the game's loaded weather list. The clock-pause option uses the target `PAUSE_CLOCK`/`_IS_CLOCK_PAUSED` Native pair with readback and conditional restoration. PC sleep-stage clock release/re-freeze behavior is not included. Unknown weather types are identified by their hash. Restore buttons return speed and weather to their previous settings.
- **Scripts** loads local Lua files that can add custom tabs and call game Natives. The archive includes [quick actions](examples/quick_actions.lua), [Native invocation](examples/native_invoke.lua), and a [player-position probe](examples/position_probe.lua).
- The DLL supports unloading and reloading through a dedicated stop event and `FreeLibraryAndExitThread`.

Temporary player and vehicle switches follow the current entity while the menu is hidden. Disabling, changing entity or unloading requests restoration of captured settings on the game script thread. A stalled script thread can prevent cleanup, which is recorded in the log. Cash and character progress changes persist as game changes rather than temporary switches. The PC modifier findings and this migration pass are documented in the [PC modifier review](analysis/pc-modifier-review.md). The Release build and both existing smoke tests pass; the added game effects still need runtime verification. The full paint/mod catalogue is not included. Vehicle spawning currently provides a small model selection and nearby-vehicle detection rather than a complete model catalogue or a game completion receipt. [Vehicle spawn IDB analysis](analysis/vehicle-spawn-scarlett.md) · [Weapon acquisition IDB analysis](analysis/weapon-acquisition-scarlett.md)

## Lua scripting

Place Lua 5.4 source files in `%LOCALAPPDATA%\gta6master\scripts`, then select **Reload scripts** on the **Scripts** tab. Each `.lua` file can register one or more tabs. Script errors appear in the log and disable the affected script.

```lua
gta6master.register_tab("My menu", function(ui)
    ui.text("Single-player script example")
    if ui.button("Write to log") then
        gta6master.log("Menu button clicked")
    end
end)
```

Available controls are `ui.text`, `ui.button`, `ui.checkbox`, `ui.slider_int`, and `ui.separator`. Use `gta6master.on_tick(interval_ms, callback)` for tasks that run every 16 to 60,000 milliseconds, including while the menu is hidden. Use `gta6master.on_event(name, callback)` for `menu.open` and `menu.close`. The event callback receives the event name.

### Native calls

`gta6master.native.invoke(hash, signature, args, callback)` accepts a 64-bit hash as a Lua integer, a decimal string, or a hexadecimal string with a `0x` prefix. The script provides the signature. For example, `{ args = { "ped", "bool" }, returns = "void" }` describes arguments of the form `{ ped, true }`.

Supported types are `bool`, `int8/uint8`, `int16/uint16`, `int32/uint32`, `int64/uint64`, `float`, `double`, `pointer`, `string`, `guid`, `ped`, `entity`, and `vector3`. Pass pointer addresses as Lua integers or hexadecimal strings. The host passes string arguments as pointers to NUL-terminated buffers and returns `string` results as integer addresses. GUID, Ped, and Entity values use the array `{ low, high }` in both arguments and results. Indices `1` and `2` contain the low and high 64-bit Lua integers. Vector3 values use a three-number array. Each call can use up to 32 Native argument slots.

Queueing returns `true, request_id` on success or `nil, error` on failure. After execution the callback receives `true, result`, `true` for a `void` return, or `false, error`. [Native call example](examples/native_invoke.lua)

### Memory API

`gta6master.memory` provides asynchronous operations. Submission returns `true, request_id` or `nil, error`. An execution error reaches the callback as `false, error`.

| Function | Success callback |
| --- | --- |
| `find_pattern(module, section, pattern, callback)` | `callback(true, address)` |
| `read(address, type, callback)` | `callback(true, value)` |
| `write(address, type, value, callback)` | `callback(true)` |
| `read(address, "bytes", length, callback)` | `callback(true, data)` |
| `write(address, "bytes", data, callback)` | `callback(true)` |

`find_pattern` looks for a unique match in the readable regions of one PE section. Select `"game"` for the detected game image, `"self"` for the process's main executable, or provide the file name of a loaded module. For example, use `".text"` as the section and `"48 8B ?? 89"` as the pattern. Each `??` matches one byte. Patterns support up to 256 bytes. Zero matches and multiple matches produce separate errors.

Pass addresses as nonzero Lua integers, decimal strings, or hexadecimal strings with a `0x` prefix. Read and write support `bool`, `int8/uint8`, `int16/uint16`, `int32/uint32`, `int64/uint64`, `float`, `double`, and `pointer`. A `bool` occupies one byte and a pointer occupies eight bytes. Lua represents a `uint64` with its highest bit set as a signed integer with the same bit pattern. Raw transfers support 1 to 65,536 bytes in a Lua string, including embedded NUL bytes. Writes require writable, non-executable pages.

Pattern scans run on a dedicated worker. A separate memory worker processes reads and writes in submission order, and the Lua scheduler delivers the callbacks. Scans, memory transfers, and Native calls use separate queues. Chain dependent operations in their completion callbacks. The game can update the same data concurrently, so reads of several fields can reflect different game updates. Reloading scripts cancels their queued memory requests and drops their old callbacks. A write already in progress can still finish.

## Runtime and diagnostics

Logs are stored at `%LOCALAPPDATA%\gta6master\logs\gta6master-<PID>.log`. They include Native handler discovery, signature validation, hook installation, player Native checks, queueing, and unload status. A DLL logging thread writes to disk.

The Native runtime identifies Scarlett `1.0.2.1` using the PE timestamp and image size. It validates the Native stubs and script-update signatures before installing the MinHook hook. It resolves Native handlers from the PE exception directory and drains the Native queue from the hooked script-update function.

The local `game_scarlett_master.exe` has SHA-256 `E95020B2FA4A721DB3DF59FDECF75621730AC559D8835252F6C3B658D5A08993`. The health, vehicle repair, and ammo refill Native argument and return layouts were checked against this executable. Their gameplay effects still need in-game confirmation. Health uses the integer Native getters from the newer supplied Native list. [ScriptHookVI Native notes](https://github.com/larpingvibecoder/gta-vi-scripthook/blob/main/docs/natives-database.md) · [GTA VI Native database](https://github.com/OnlyMoisties/gta6-native-db)

The invincibility, stamina, and wanted-level hashes each matched once in `.text` of the tested Xbox image. Invincibility was verified in-game on this build. Stamina and wanted-level effects still need individual Xbox verification. The player controls call `SET_PED_STAMINA_FULL_FRACTION(ped, 1.0)`, `SET_PLAYER_WANTED_LEVEL(ped, 0)`, and `SET_MAX_WANTED_LEVEL(level)` for these actions.

## Building

GitHub Actions builds Windows x64 Release on pushes to `main`, pull requests targeting `main`, and manual runs. Open **Actions → Windows build**, select a successful run, and download **GTAVI-Master-windows-x64** from **Artifacts**. Extract the artifact to get the program ZIP, which includes the programs, usage guide, Lua examples, and licenses. The workflow uses `BUILD_TESTING=OFF`.

Install Visual Studio 2022 with the C++ desktop workload and CMake 3.24 or later. CMake builds Lua 5.4.8 statically. It verifies the dependency archives and uses local copies when present in the repository root.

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

The ZIP contains the MIT project license and the licenses for Dear ImGui v1.92.6, MinHook v1.3.4, and Lua 5.4.8. [Project license](LICENSE)

CTest uses a standalone Win32 host to exercise loading, startup logging, menu visibility, title-bar dragging, control hit testing, unloading, reloading, and the Lua memory API. Test **Insert** and **Esc** with the actual game window focused. In-game testing confirmed that the loader found the correct runner, the DLL loaded, the log recorded 6,818 Native handlers and hook initialization, and VIctory remained responsive.
