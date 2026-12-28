-- What flies: magic, arrows, bullets. All of them are of the same kind in this game.
--
-- What the friend's Sora throws is only seen here: its hits arrive as hits. What an enemy moved by
-- the friend throws is as dangerous here as there.
local sora, loader = require("sora"), require("loader")

local NEW, AT, END = 48, 49, 50
local PLACE = "<BI2fffff"
-- How much of the life the friend's cure gives back, and how near one has to be.
local CURES, NEAR = { { "MagCuragan", 1 }, { "MagCuraga", 1 }, { "MagCura", 0.7 }, { "MagCure", 0.4 } }, 600
local LOOK, SEND, LOST, MOST = 0.03, 0.05, 2, 40 -- seconds, and how many at once

return function(send, foes)
    local self = { sent = 0, made = 0, unknown = {} }
    local ours, copies, theirs, last, looked_at, sent_at = {}, {}, {}, 0, 0, 0

    local function place(id, kind, shot)
        local at, look = shot:K2_GetActorLocation(), shot:K2_GetActorRotation()
        return string.pack(PLACE, kind, id, at.X, at.Y, at.Z, look.Pitch, look.Yaw)
    end

    -- Whose it is: "" for this Sora, the name of an enemy that is moved here, or nil.
    local function whose(shot)
        local by = shot.Instigator
        if not by:IsValid() then by = shot.Owner end
        if not by:IsValid() then return nil end
        local pawn, address = sora.pawn(), by:GetAddress()
        if pawn and pawn:GetAddress() == address then return "" end
        for key, foe in pairs(foes.mine) do
            if foe.owner and foe.actor:IsValid() and foe.actor:GetAddress() == address then return key end
        end
        return nil
    end

    local function look(telling)
        local seen, count = {}, 0
        for _, shot in ipairs(FindAllOf("TresProjectileBase") or {}) do
            if shot:IsValid() and not shot:IsActorBeingDestroyed() then
                local address = shot:GetAddress()
                seen[address] = true
                local one = ours[address]
                if one == nil and not copies[address] then
                    local who = whose(shot)
                    if who and count < MOST then
                        last = (last + 1) & 0xFFFF
                        one = { id = last }
                        send(place(last, NEW, shot) .. string.pack("<s2s2", shot:GetClass():GetFullName():match("(%S+)$"), who), true)
                        self.sent = self.sent + 1
                    end
                    ours[address] = one or false
                end
                if one then
                    count = count + 1
                    if telling then send(place(one.id, AT, shot)) end
                end
            end
        end
        for address, one in pairs(ours) do
            if not seen[address] then
                if one then send(string.pack("<BI2", END, one.id), true) end
                ours[address] = nil
            end
        end
        for address in pairs(copies) do
            if not seen[address] then copies[address] = nil end
        end
    end

    local function make(now, class, who, friend, x, y, z, pitch, yaw)
        local pawn = sora.pawn()
        if not pawn then return nil end
        local by = friend
        if who ~= "" then
            local foe = foes.mine[who]
            by = foe and not foe.owner and foe.actor
        end
        if not by or not by:IsValid() then return nil end
        local kind = loader.class(class, pawn, now)
        if not kind then
            self.unknown[class] = true
            return nil
        end
        local game = loader.find("/Script/Engine.Default__GameplayStatics")
        local turn = loader.find("/Script/Engine.Default__KismetMathLibrary"):MakeTransform({ X = x, Y = y, Z = z }, { Pitch = pitch, Yaw = yaw, Roll = 0 }, { X = 1, Y = 1, Z = 1 })
        local shot = game:BeginDeferredActorSpawnFromClass(pawn, kind, turn, 1, by)
        if not shot:IsValid() then return nil end
        shot.Instigator = by
        copies[shot:GetAddress()] = true
        if who == "" then shot:SetActorEnableCollision(false) end
        game:FinishSpawningActor(shot, turn)
        if not shot:IsValid() then return nil end
        self.made = self.made + 1
        return shot
    end

    local function cure(class, x, y, z)
        for _, one in ipairs(CURES) do
            if class:find(one[1], 1, true) then
                local pawn = sora.pawn()
                if not pawn then return end
                local at, hp, most = pawn:K2_GetActorLocation(), pawn:GetHitPoint(), pawn:GetMaxHitPoint()
                if hp > 0 and (at.X - x) ^ 2 + (at.Y - y) ^ 2 + (at.Z - z) ^ 2 < NEAR ^ 2 then
                    pawn:SetHitPoint(math.min(most, hp + math.floor(most * one[2])))
                    self.cured = (self.cured or 0) + 1
                end
                return
            end
        end
    end

    -- What it leaves behind when it bursts is another one, and arrives by itself.
    local function finish(id)
        local one = theirs[id]
        theirs[id] = nil
        if one and one.shot:IsValid() and not one.shot:IsActorBeingDestroyed() then one.shot:K2_DestroyActor() end
    end

    function self:update(now, here)
        if now - looked_at >= LOOK then
            looked_at = now
            local telling = now - sent_at >= SEND
            if telling then sent_at = now end
            if here then look(telling) end
        end
        for id, one in pairs(theirs) do
            if now - one.heard > LOST then
                finish(id)
            elseif one.shot:IsValid() and not one.shot:IsActorBeingDestroyed() then
                -- It goes on as it was going until there is news.
                local ahead = math.min(now - one.heard, 0.15)
                one.shot:K2_SetActorLocationAndRotation({ X = one.x + one.vx * ahead, Y = one.y + one.vy * ahead, Z = one.z + one.vz * ahead },
                    { Pitch = one.pitch, Yaw = one.yaw, Roll = 0 }, false, {}, false)
            else
                theirs[id] = nil
            end
        end
    end

    -- `friend` is the body of the friend on the screen, if there is one.
    function self:take(data, now, friend)
        local kind = data:byte(1)
        if kind < NEW or kind > END then return false end
        if kind == END then
            local _, id = string.unpack("<BI2", data)
            finish(id)
            return true
        end
        local _, id, x, y, z, pitch, yaw, at = string.unpack(PLACE, data)
        local one = theirs[id]
        if kind == NEW then
            local class, who = string.unpack("<s2s2", data, at)
            if who == "" then cure(class, x, y, z) end
            local shot = make(now, class, who, friend, x, y, z, pitch, yaw)
            if shot then theirs[id] = { shot = shot, x = x, y = y, z = z, vx = 0, vy = 0, vz = 0, pitch = pitch, yaw = yaw, heard = now } end
        elseif one then
            local passed = math.max(now - one.heard, SEND)
            one.vx, one.vy, one.vz = (x - one.x) / passed, (y - one.y) / passed, (z - one.z) / passed
            one.x, one.y, one.z, one.pitch, one.yaw, one.heard = x, y, z, pitch, yaw, now
        end
        return true
    end

    function self:clear()
        for id in pairs(theirs) do finish(id) end
        ours = {}
    end
    return self
end
