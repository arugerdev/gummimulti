-- The same loot for both: what falls in one game falls in the other, whoever picks it up takes it from both,
-- and what one breaks breaks for the friend too.
local sora, loader = require("sora"), require("loader")

local PRIZE, TAKEN, BROKEN, ASK = 96, 97, 98, 99
local ONE = "<I2Bfffhhh" -- number, kind, place and speed
local LOOK = 3 -- seconds between searches for things that can be broken
local EACH = 40 -- how many of them are asked in each frame
local BOX = 13 -- from this kind on they carry an object, and each game gives its own
local NEAR, FELL = 700, 4 -- a fallen enemy leaves its loot this close and this soon

-- What the game has just made, until it is looked at. The notice stays for good.
if not _G.GummiMultiLoot then
    _G.GummiMultiLoot = { new = {} }
    NotifyOnNewObject("/Script/TresGame.TresPrizeBase", function(prize)
        local new = _G.GummiMultiLoot.new
        if #new < 400 then new[#new + 1] = prize end
    end)
end

return function(send, foes)
    local self = { sent = 0, made = 0, broke = 0, dropped = 0 }
    local mine, theirs, last = {}, {}, 0 -- loot by number: the one from here and the one from the friend
    local things, asked, looked_at = {}, 0, -99
    local broken, waiting = {}, {} -- by name; `waiting` are those that are not loaded here yet
    local fresh, polled = true, 0

    local function short(speed) return math.floor(math.max(-32000, math.min(32000, speed))) end
    local function library() return loader.find("/Script/TresGame.Default__TresGameBlueprintLibrary") end

    -- What a fallen enemy of the friend leaves here is already coming from there.
    local function repeated(place, now)
        for _, foe in pairs(foes.mine) do
            if foe.fallen and foe.died and now - foe.died < FELL and foe.actor:IsValid() then
                local at = foe.actor:K2_GetActorLocation()
                if math.abs(at.X - place.X) < NEAR and math.abs(at.Y - place.Y) < NEAR and math.abs(at.Z - place.Z) < NEAR then return true end
            end
        end
        return false
    end

    local function fallen(now, here)
        local new = _G.GummiMultiLoot.new
        if #new == 0 then return end
        _G.GummiMultiLoot.new = {}
        if not here then return end
        local out = {}
        for _, prize in ipairs(new) do
            if prize:IsValid() and not prize:GetFullName():find("Default__") and prize.m_Kind < BOX then
                local place = prize:K2_GetActorLocation()
                if repeated(place, now) then
                    self.dropped = self.dropped + 1
                    prize:K2_DestroyActor()
                else
                    local speed = prize.MyMovement:IsValid() and prize.MyMovement.Velocity or { X = 0, Y = 0, Z = 0 }
                    last = last % 65535 + 1
                    mine[last] = prize
                    out[#out + 1] = string.pack(ONE, last, prize.m_Kind, place.X, place.Y, place.Z, short(speed.X), short(speed.Y), short(speed.Z))
                    self.sent = self.sent + 1
                    if #out == 30 then
                        send(string.char(PRIZE) .. table.concat(out), true)
                        out = {}
                    end
                end
            end
        end
        if #out > 0 then send(string.char(PRIZE) .. table.concat(out), true) end
    end

    local function make(data)
        local pawn = sora.pawn()
        if not pawn then return end
        local at = 2
        while at + string.packsize(ONE) - 1 <= #data do
            local id, kind, x, y, z, a, b, c
            id, kind, x, y, z, a, b, c, at = string.unpack(ONE, data, at)
            if kind < BOX then
                local new = _G.GummiMultiLoot.new
                local before = #new
                library():CreatePrize(pawn, { X = x, Y = y, Z = z }, kind)
                local prize = #new > before and table.remove(new) or nil
                if prize and prize:IsValid() then
                    if prize.MyMovement:IsValid() then prize.MyMovement.Velocity = { X = a, Y = b, Z = c } end
                    theirs[id] = prize
                    self.made = self.made + 1
                end
            end
        end
    end

    -- Who is picking up what.
    local function watch(list, from_here)
        for id, prize in pairs(list) do
            if not prize:IsValid() then
                list[id] = nil
            elseif prize.m_pGetter:IsValid() then
                list[id] = nil
                send(string.pack("<BBI2", TAKEN, from_here and 1 or 0, id), true)
            end
        end
    end

    local function name_of(thing) return thing:GetFullName():match("(%S+)$") end

    local function shatter(name, before)
        local thing = StaticFindObject(name)
        if not thing or not thing:IsValid() then return false end
        broken[name] = true
        if thing:BP_IsDestroyedGimmickForPlan() then return true end
        -- Its loot comes from the friend.
        pcall(function() thing.TresPrizeGen.m_PrizeDataAsset = nil end)
        self.broke = self.broke + 1
        if before then thing:RequestForceDestroyedGimmickForPlan() else thing:RequestDestroyGimmickForPlan(true) end
        return true
    end

    local function search(now)
        looked_at, things, asked = now, {}, 0
        for _, counter in ipairs(FindAllOf("TresGimmickHitCountComponent") or {}) do
            local thing = counter:IsValid() and counter:GetOwner()
            if thing and thing:IsValid() and thing:IsA("/Script/TresGame.TresGimmickActor") then
                local name = name_of(thing)
                if name:find("PersistentLevel", 1, true) then things[#things + 1] = { thing = thing, name = name } end
            end
        end
        for name in pairs(waiting) do
            if shatter(name, true) then waiting[name] = nil end
        end
    end

    local function breaking(now, here)
        if now - looked_at > LOOK then search(now) end
        for _ = 1, math.min(EACH, #things) do
            asked = asked % #things + 1
            local one = things[asked]
            if one.thing:IsValid() and not broken[one.name] and one.thing:BP_IsDestroyedGimmickForPlan() then
                broken[one.name] = true
                if here then send(string.pack("<BBs2", BROKEN, 0, one.name), true) end
            end
        end
    end

    -- `here` says whether both are in this map, and `playing` whether there is a player.
    function self:update(now, here, playing)
        if not playing then
            self:clear()
            fresh = true
            return
        end
        if here and fresh then
            fresh = false
            send(string.char(ASK), true)
        end
        fallen(now, here)
        polled = polled + 1
        if here and polled % 3 == 0 then
            watch(mine, true)
            watch(theirs, false)
        end
        breaking(now, here)
    end

    function self:take(data)
        local kind = data:byte(1)
        if kind == PRIZE then
            make(data)
        elseif kind == TAKEN then
            local _, from_there, id = string.unpack("<BBI2", data)
            local list = from_there == 1 and theirs or mine
            local prize = list[id]
            list[id] = nil
            if prize and prize:IsValid() and not prize.m_pGetter:IsValid() then prize:K2_DestroyActor() end
        elseif kind == BROKEN then
            local _, before, name = string.unpack("<BBs2", data)
            if not broken[name] and not shatter(name, before == 1) then waiting[name] = true end
        elseif kind == ASK then
            for name in pairs(broken) do send(string.pack("<BBs2", BROKEN, 1, name), true) end
        else
            return false
        end
        return true
    end

    function self:clear()
        mine, theirs, things, broken, waiting, looked_at = {}, {}, {}, {}, {}, -99
        _G.GummiMultiLoot.new = {}
    end
    -- A new connection: what is broken here has to be told again.
    function self:again() mine, theirs, waiting, fresh = {}, {}, {}, true end
    return self
end
