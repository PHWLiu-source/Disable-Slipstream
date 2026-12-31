-- No Catch-Up (VISE script, GTA VI 1.0.2.1)
-- Turns off slipstreaming (drafting) and clears global race rubber banding.

local reported = {}
local function once(key, text)
    if not reported[key] then
        reported[key] = true
        vise.log("no_catchup: " .. text)
    end
end

local function call(name, signature, ...)
    local ok, result = pcall(vise.native.call, name, signature, ...)
    if ok then
        once(name, "ok " .. name)
    else
        once(name, "FAILED " .. name .. ": " .. tostring(result))
    end
    return ok, result
end

vise.log("no_catchup: loaded")

-- Every tick, because a race may switch these back on.
vise.on_tick(function()
    if not vise.native.available() then
        return
    end

    call("VEHICLE::SET_ENABLE_VEHICLE_SLIPSTREAMING", "b->", false)
    call("VEHICLE::_RACE_CLEAR_GLOBAL_RUBBER_BANDING", "->")

    -- Says so in the log if the game still gives you a slipstream.
    local ok_ped, ped = call("PLAYER::PLAYER_PED_ID", "->h")
    if ok_ped and vise.native.handle_valid(ped) then
        local ok, drafting = call("PED::IS_USING_SLIPSTREAM", "h->b", ped)
        if ok and drafting then
            once("drafting", "slipstream is STILL active")
        end
    end
end)
