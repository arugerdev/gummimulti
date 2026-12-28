-- The enemies, shared.
--
-- Each enemy comes from a point of the map with the same name in both games. One of the two games
-- moves it (it owns it) and the other copies it, with its mind stopped. The hits of the one who
-- copies travel to the one who owns. An enemy that goes for the friend changes hands, so that
-- nobody fights against something that arrives late. Whoever pauses the game leaves theirs to the friend.
-- So does whoever falls: the game clears all the enemies then, and nobody has defeated them.
local movement, sora, puppet, loader = require("movement"), require("sora"), require("puppet"), require("loader")

local STATE, KEY, NAME, HAVE, HIT, DEAD, GIVE, STILL = 32, 33, 34, 35, 36, 37, 38, 39
local HEAD = "<BI2Bi4I4"
local PARTS = { "FullBody" }
local LOOK, SEND, ALONE = 0.15, 0.03, 1.5 -- seconds: between searches, between messages, and without news until it is taken back
local RECENT = 300 -- seconds: a fight that ended this long ago is over for the friend too
local INSIST = 5 -- seconds that somebody who fell for the friend is brought down here, if they do not fall at once
local HOLD, WISH = 3, 0.8 -- seconds: with the same owner at least, and wanting to change until it does
local SHARE, NEAR = 1, 2500 -- seconds between enemies handed over to share them out, and how near the friend has to be

local function key_of(actor)
    local point = actor.m_LevelEntity
    return point:IsValid() and point:GetFullName():match("(%S+)$") or nil
end
local function far(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.y - b.y) ^ 2 + (a.z - b.z) ^ 2) end

local WEIGH, CROWD, AWAY = 0.1, 8, 1500 -- seconds between looks at whom one goes for, how many are many, and far

-- `send(data, reliable)`; `host()` says who decides when both own the same one,
-- and `tough()` how many times harder they are to bring down.
return function(send, host, tough)
    local self = { mine = {}, theirs = {}, hits = 0, taken = 0, given = 0, summoned = 0 }
    local ids, last, looked_at, sent_at, heard, done = {}, 0, -1, 0, {}, {}
    local ours, shared_at, round = self.mine, 0, 0
    local frame = 0
    local still, still_told, their_still = false, false, false -- whose game is paused
    local down, fell = false, nil -- the player here has fallen, and which body it was

    local function hurt(foe, amount)
        local pawn = sora.pawn()
        if not pawn or not foe.actor:IsValid() then return end
        loader.find("/Script/Engine.Default__GameplayStatics"):ApplyDamage(foe.actor, amount, pawn.Controller, pawn, loader.find("/Script/Engine.DamageType"))
    end

    local function own(foe, turn, now)
        foe.owner, foe.turn, foe.since, foe.wish, foe.last, foe.turns = true, turn, now, nil, {}, {}
        if foe.actor:IsValid() then
            foe.actor:SetStopAI(false)
            foe.hp = foe.actor:GetHitPoint()
        end
    end
    local function copy(foe, now)
        foe.owner, foe.since, foe.last, foe.sent, foe.base = false, now, {}, 0, nil
        if foe.actor:IsValid() then
            foe.actor:SetStopAI(true)
            foe.hp = foe.actor:GetHitPoint()
        end
        send(string.pack("<Bs2", HAVE, foe.key), true)
    end

    -- The game does not let the life of an enemy go over its most. So instead of having more,
    -- they get back a part of what each blow takes away. Returns what they have left.
    local function endure(foe, before)
        local times, hp = tough and tough() or 1, foe.actor:GetHitPoint()
        if times > 1 and hp > 0 and hp < before then
            hp = hp + math.floor((before - hp) * (1 - 1 / times))
            foe.actor:SetHitPoint(hp)
        end
        return hp
    end

    -- What there is now in this map.
    local function look(now)
        local seen = {}
        for _, actor in ipairs(FindAllOf("TresEnemyPawnBase") or {}) do
            if actor:IsValid() and not actor:IsActorBeingDestroyed() and actor.MyMesh:IsValid() then
                local key = key_of(actor)
                if key then
                    seen[key] = true
                    local foe = ours[key]
                    if not foe or not foe.actor:IsValid() or foe.actor:GetAddress() ~= actor:GetAddress() then
                        -- The game puts away the enemies that are far. If this one comes back without having
                        -- fallen here, the friend is told as if it was new, in case it fell there.
                        if not done[key] and not (foe and (foe.hp <= 0 or foe.fallen)) then ids[key] = nil end
                        foe = { key = key, actor = actor, turn = 0, received = 0 }
                        ours[key], done[key] = foe, nil
                        own(foe, 0, now)
                    end
                end
            end
        end
        for key, foe in pairs(ours) do
            if not seen[key] then
                if foe.owner and foe.hp <= 0 and not foe.told and not down then send(string.pack("<Bs2", DEAD, key), true) end
                if foe.hp <= 0 or foe.fallen then done[key] = now end
                ours[key] = nil
            end
        end
    end

    local function tell(foe, now)
        local id = ids[foe.key]
        if not id then
            last = last + 1
            id = last
            ids[foe.key] = id
            send(string.pack("<BI2s2", KEY, id, foe.key), true)
            foe.writer = nil
        end
        foe.writer = foe.writer or movement.writer(PARTS)
        local data, names = foe.writer:write(now, sora.body(foe.actor, foe.turns))
        for _, name in ipairs(names) do send(string.pack("<BI2", NAME, id) .. name, true) end
        send(string.pack(HEAD, STATE, id, foe.turn & 0xFF, foe.hp, foe.received) .. data)
    end

    local function hand_over(foe, now)
        foe.turn = foe.turn + 1
        self.given = self.given + 1
        send(string.pack("<Bs2I4", GIVE, foe.key, foe.turn), true)
        copy(foe, now)
    end

    -- `many`: more go for the one here than for the friend.
    local function lead(foe, now, me, friend, many)
        local hp = endure(foe, foe.hp)
        if hp < foe.hp then foe.hit_at = now end
        foe.hp = hp
        if hp <= 0 then
            foe.died = foe.died or now
            if not foe.told then
                foe.told = true
                send(string.pack("<Bs2", DEAD, foe.key), true)
            end
            return
        end
        -- Whom it goes for: the one who is much nearer, or the only one who hits it.
        if foe.shared and friend and still and not their_still then
            hand_over(foe, now)
        elseif foe.shared and friend and not still and not their_still and now - foe.since > HOLD and now - (foe.weighed or 0) > WEIGH then
            foe.weighed = now
            local place = foe.actor:K2_GetActorLocation()
            local at = { x = place.X, y = place.Y, z = place.Z }
            local mine, theirs = far(at, me), far(at, friend)
            local only = now - (foe.friend_at or -99) < 2 and now - (foe.hit_at or -99) > 4
            local share = many and theirs < NEAR and mine > theirs * 0.6 and now - shared_at > SHARE
            if only or share or (theirs < mine * 0.6 and mine - theirs > 300) then
                foe.wish = foe.wish or now
                if share or now - foe.wish > WISH then
                    shared_at = now
                    hand_over(foe, now)
                end
            else
                foe.wish = nil
            end
        end
    end

    local function follow(foe, now, me)
        local far_one = self.theirs[foe.key]
        if not far_one or now - far_one.heard > ALONE and now - foe.since > ALONE then return own(foe, foe.turn, now) end
        local hp = foe.actor:GetHitPoint()
        if hp < foe.hp then
            local amount = foe.hp - hp
            foe.sent, self.hits = foe.sent + amount, self.hits + 1
            send(string.pack("<Bs2I4", HIT, foe.key, amount), true)
        end
        foe.hp = hp
        if hp <= 0 then
            -- It falls here too, in its own way.
            foe.actor:SetStopAI(false)
            foe.fallen, foe.died = true, now
            return
        end
        if far_one.received then
            -- What the owner has not counted yet has already been taken off here.
            foe.base = foe.base or far_one.received
            local real = far_one.hp - math.max(0, foe.sent - (far_one.received - foe.base))
            if real > 0 and real ~= hp then
                foe.actor:SetHitPoint(real)
                foe.hp = real
            end
        end
        -- The start of a battle wakes them up.
        if not foe.actor:IsStopAI() then foe.actor:SetStopAI(true) end
        local state = far_one.reader:now(now)
        if state then
            foe.away = far(state, me) > AWAY
            puppet.move(foe.actor, foe.last, state, self)
        end
    end

    -- `friend` is where the friend is, or nil if they are not here.
    function self:update(now, me, friend)
        local pawn = sora.pawn()
        -- There is no way back from it, even with life again: only another body, after continuing.
        if pawn and pawn:GetHitPoint() <= 0 then fell = pawn:GetAddress() end
        down = pawn ~= nil and pawn:GetAddress() == fell
        if now - looked_at >= LOOK then
            looked_at = now
            look(now)
        end
        frame = frame + 1
        still = down or pawn ~= nil and loader.find("/Script/Engine.Default__GameplayStatics"):IsGamePaused(pawn)
        if friend and still ~= still_told then
            still_told = still
            send(string.char(STILL, still and 1 or 0), true)
        end
        if down then
            for _, foe in pairs(ours) do
                if friend and not their_still and foe.owner and foe.shared and foe.hp > 0 and foe.actor:IsValid() then hand_over(foe, now) end
            end
            return
        end
        local telling = friend and now - sent_at >= SEND
        if telling then sent_at, round = now, round + 1 end
        local more, crowd = 0, 0
        for _, foe in pairs(ours) do
            if foe.hp > 0 then crowd = crowd + 1 end
            if foe.hp > 0 and not foe.fallen and (foe.shared or not foe.owner) then more = more + (foe.owner and 1 or -1) end
        end
        for _, foe in pairs(ours) do
            if foe.actor:IsValid() and foe.actor.MyMesh:IsValid() then
                -- The last blow may not count in the middle of a scene.
                if foe.fallen and foe.told and now - foe.died < INSIST and looked_at == now and foe.actor:GetHitPoint() > 0 then
                    hurt(foe, foe.actor:GetHitPoint() + 9999)
                end
                if foe.owner then
                    -- Two of difference, or the last one would come and go for ever.
                    lead(foe, now, me, friend, more > 1)
                    if not foe.owner then more = more - 2 end
                    -- When there are many, half of them each time.
                    if telling and foe.owner and foe.hp > 0 then
                        foe.half = foe.half or math.random(0, 1)
                        if crowd <= CROWD or (foe.half + round) % 2 == 0 then tell(foe, now) end
                    end
                elseif not foe.fallen then
                    foe.half = foe.half or math.random(0, 1)
                    -- With many, the ones that are far move in one of each two frames.
                    if crowd <= CROWD or not foe.away or (foe.half + frame) % 2 == 0 then follow(foe, now, me) end
                end
            end
        end
    end

    -- Returns whether the message was for here.
    function self:take(data, now)
        local kind = data:byte(1)
        if kind < STATE or kind > STILL then return false end
        if kind == STATE then
            local _, id, turn, hp, received, at = string.unpack(HEAD, data)
            local far_one = heard[id]
            if not far_one then return true end
            far_one.hp, far_one.received, far_one.heard = hp, received, now
            far_one.reader:take(data:sub(at), now)
            local foe = ours[far_one.key]
            if foe and foe.owner and not foe.told and (turn > foe.turn or turn == foe.turn and not host()) then
                foe.turn = turn
                copy(foe, now)
            end
        elseif kind == KEY then
            local _, id, key = string.unpack("<BI2s2", data)
            heard[id] = { key = key, reader = movement.reader(PARTS), heard = now, hp = 0 }
            self.theirs[key] = heard[id]
            local ended = ours[key] and ours[key].died or not ours[key] and done[key]
            if ended and now - ended < RECENT then send(string.pack("<Bs2", DEAD, key), true) end
        elseif kind == STILL then
            their_still = data:byte(2) == 1
        elseif kind == NAME then
            local _, id, at = string.unpack("<BI2", data)
            if heard[id] then heard[id].reader:take(data:sub(at), now) end
        else
            local _, key, at = string.unpack("<Bs2", data)
            local foe = ours[key]
            if not foe or not foe.actor:IsValid() then return true end
            if kind == HAVE then
                foe.shared = true
            elseif kind == HIT then
                if foe.owner then
                    local amount = string.unpack("<I4", data, at)
                    foe.received, foe.friend_at, self.taken = foe.received + amount, now, self.taken + 1
                    foe.hp = endure(foe, foe.hp)
                    hurt(foe, amount)
                    foe.hp = endure(foe, foe.hp)
                end
            elseif kind == DEAD then
                if foe.owner and not foe.told or not foe.owner and not foe.fallen then
                    foe.told, foe.fallen, foe.died = true, true, now
                    foe.actor:SetStopAI(false)
                    hurt(foe, foe.actor:GetHitPoint() + 9999)
                end
            elseif kind == GIVE then
                foe.shared = true
                own(foe, (string.unpack("<I4", data, at)), now)
            end
        end
        return true
    end

    -- The friend starts again from nothing: another map, or a new connection.
    function self:forget_theirs() heard, self.theirs, their_still = {}, {}, false end
    function self:forget_mine() ids, last, still_told = {}, 0, false end
    function self:stop()
        for _, foe in pairs(ours) do
            if not foe.owner and foe.actor:IsValid() then foe.actor:SetStopAI(false) end
        end
        ours, self.mine = {}, {}
    end
    self.missing, self.plays, self.fixes = {}, 0, 0
    return self
end
