-- Switch built-in trainer options from Lua.
-- gta6master.trainer.set is asynchronous for options that run on the game script
-- thread: trainer.enabled reports the new state once the game has applied it.

local trainer = gta6master.trainer
local status = "Ready"

local function set(name, value)
    local ok, err = trainer.set(name, value)
    status = ok and (name .. " requested " .. (value and "on" or "off")) or (name .. ": " .. err)
end

-- Keep a few options on whenever they are available. Reasserting a state that is
-- already active does nothing, so this is cheap to run every tick.
local keep_on = { "infinite_stamina", "never_wanted", "auto_repair" }
local keep_on_enabled = false

gta6master.on_tick(1000, function()
    if not keep_on_enabled then return end
    for _, name in ipairs(keep_on) do
        if trainer.available(name) and not trainer.enabled(name) then
            -- Only one queued player action runs at a time; try the rest next tick.
            if not trainer.set(name, true) then return end
        end
    end
end)

gta6master.register_tab("Trainer options", function(ui)
    local changed, value = ui.checkbox("Keep stamina, never wanted and auto repair on", keep_on_enabled)
    if changed then keep_on_enabled = value end
    ui.separator()
    for _, name in ipairs(trainer.list()) do
        local label = trainer.available(name) and name or (name .. " (unavailable)")
        local toggled, enabled = ui.checkbox(label, trainer.enabled(name))
        if toggled then set(name, enabled) end
    end
    ui.separator()
    ui.text("Status: " .. status)
end)
