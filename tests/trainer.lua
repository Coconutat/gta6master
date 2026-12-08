local trainer = gta6master.trainer

local names = trainer.list()
assert(type(names) == "table" and #names > 0, "trainer.list returned no options")
local seen = {}
for _, name in ipairs(names) do
    assert(type(name) == "string" and not seen[name], "duplicate trainer option " .. tostring(name))
    seen[name] = true
    assert(type(trainer.available(name)) == "boolean")
    local enabled = trainer.enabled(name)
    assert(type(enabled) == "boolean")
    -- Reasserting the current state never queues anything and always succeeds.
    assert(trainer.set(name, enabled) == true)
    if not enabled and not trainer.available(name) then
        local ok, err = trainer.set(name, true)
        assert(ok == nil and err:find("unavailable"), name .. ": " .. tostring(err))
    end
end
assert(seen.invincibility and seen.noclip and seen.never_wanted)

for _, call in ipairs({ trainer.available, trainer.enabled }) do
    local value, err = call("no_such_option")
    assert(value == nil and err:find("unknown"))
end
local ok, err = trainer.set("no_such_option", true)
assert(ok == nil and err:find("unknown"))
ok, err = trainer.set("noclip", 1)
assert(ok == nil and err:find("boolean"))

gta6master.log("Trainer API smoke passed")
