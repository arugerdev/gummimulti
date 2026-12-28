-- The friend on the screen: a Sora like the ones of the scenes, without control or player's logic.
local SNAP = 2
local FLAT = { Pitch = 0, Yaw = 0, Roll = 0 }

local loader = require("loader")
local puppet = {}
local AGAIN = 0.3 -- seconds until something that could not be played is tried again
-- What is always there: without the animation of the other one, at least it does not slide.
local STILL, RUNNING, FAST = "idleN", "~RunLoopN", 120

-- Returns how long it lasts, or nil while the game is still loading it.
local function play(anim, slot, part, near, now)
    if not part.clip:find("/", 1, true) then
        return anim:SQEX_AnimPlayAnimset(FName((part.clip:gsub("^~", ""))), slot, 0.1, part.loop, part.rate, false, 1, 1)
    end
    local kind, path = part.clip:match("^(%S+) (%S+)$")
    if kind ~= "AnimSequence" then return 0 end
    local file = loader.thing(path, near, now)
    if not file then
        if (loader.tried[path] or 0) < loader.tries then return nil end
        return 0
    end
    return anim:SQEX_PlaySlotAnimation(file, slot, 0.1, part.loop, part.rate, false, 1, 1)
end

-- `last` remembers what is being played; `notes` counts, for the tests.
function puppet.move(body, last, state, notes)
    if not body:IsValid() then return end
    body:K2_SetActorLocationAndRotation({ X = state.x, Y = state.y, Z = state.z }, { Pitch = 0, Yaw = state.yaw, Roll = 0 }, false, {}, true)
    if not body.MyMesh:IsValid() then return end
    local anim = body.MyMesh:GetAnimInstance()
    if not anim:IsValid() then return end
    for name, part in pairs(state.parts) do
        local slot, before, now = FName(name), last[name], os.clock()
        local lost = before and before.length <= 0 and before.clip == part.clip and now - before.tried > AGAIN
        if not before or before.clip ~= part.clip or before.turn ~= part.turn or lost then
            local length = play(anim, slot, part, body, now)
            part.length, part.tried = length or 0, now
            if not length then
                part = before
            elseif length > 0 then
                notes.plays = notes.plays + 1
                if part.at > 0.05 then anim:SQEX_AnimSetCurrentTime(slot, part.loop and part.at % length or math.min(part.at, length)) end
                if name == "FullBody" and part.clip:sub(1, 1) == "~" then anim:SQEX_AnimSetBlendSpaceParam(slot, state.speed, 0, 0) end
            else
                if name == "FullBody" and notes.person then
                    local usual = state.speed > FAST and RUNNING or STILL
                    if not before or before.usual ~= usual then anim:SQEX_AnimPlayAnimset(FName((usual:gsub("^~", ""))), slot, 0.1, true, 1, false, 1, 1) end
                    if usual == RUNNING then anim:SQEX_AnimSetBlendSpaceParam(slot, state.speed, 0, 0) end
                    part.usual = usual
                end
                notes.missing[part.clip] = (notes.missing[part.clip] or 0) + 1
            end
        else
            part.length, part.tried, part.usual = before.length, before.tried, before.usual
            if name == "FullBody" and part.length > 0 and not part.loop then
                local point = math.min(part.at, part.length)
                if math.abs(anim:SQEX_AnimGetCurrentTime(slot) - point) > 0.12 and point < part.length - 0.05 then
                    anim:SQEX_AnimSetCurrentTime(slot, point)
                    notes.fixes = notes.fixes + 1
                end
            end
            -- Running is a mixture that depends on the speed.
            if name == "FullBody" and part.clip:sub(1, 1) == "~" then anim:SQEX_AnimSetBlendSpaceParam(slot, state.speed, 0, 0) end
        end
        last[name] = part
    end
end

-- `near` is a character of the same world and `kind`, the class of the body.
function puppet.create(near, kind, place)
    local world = near:GetWorld()
    local body = world:SpawnActor(kind, place, FLAT)
    if not body:IsValid() then return nil end
    body:SetActorEnableCollision(false)
    body:SetActorHiddenInGame(false)

    local self = { last = {}, missing = {}, fixes = 0, plays = 0, hands = {}, hidden = false, person = true }

    function self:alive() return body:IsValid() end
    function self:actor() return body end

    local function let_go()
        for _, hand in ipairs(self.hands) do
            if hand.actor:IsValid() then hand.actor:K2_DestroyActor() end
        end
        self.hands = {}
    end

    local function hold(hands, now)
        local kinds = {}
        for i, hand in ipairs(hands) do
            kinds[i] = loader.class(hand.kind, body, now)
            if not kinds[i] then return false end
        end
        let_go()
        for i, hand in ipairs(hands) do
            local actor = world:SpawnActor(kinds[i], place, FLAT)
            if actor and actor:IsValid() then
                actor:SetActorEnableCollision(false)
                actor:K2_AttachToComponent(body.MyMesh, FName(hand.socket), SNAP, SNAP, SNAP, false)
                self.hands[#self.hands + 1] = { actor = actor, kind = hand.kind, socket = hand.socket }
            else
                self.missing[hand.kind] = (self.missing[hand.kind] or 0) + 1
            end
        end
        return true
    end

    -- Puts on the same as the other one. What is still being loaded is left as it was.
    -- Returns whether the body is already the one of the look.
    function self:dress(look, now)
        if not body:IsValid() or not body.MyMesh:IsValid() then return false end
        if look.body ~= self.body then
            -- The friend may wear something that this game has not needed yet.
            local mesh, anim = loader.thing(look.body, body, now), loader.thing(look.anim, body, now)
            if mesh and anim then
                self.body = look.body
                local worn = body.MyMesh.SkeletalMesh
                if not worn:IsValid() or worn:GetAddress() ~= mesh:GetAddress() then
                    body.MyMesh:SqEX_SetSkeletalMesh(mesh, true, true)
                    body.MyMesh:SetAnimInstanceClass(anim)
                    self.last = {}
                end
            else
                self.missing[look.body] = (self.missing[look.body] or 0) + 1
            end
        end
        local same = #look.hands == #self.hands
        for i, hand in ipairs(look.hands) do
            local mine = self.hands[i]
            same = same and mine and mine.kind == hand.kind and mine.socket == hand.socket and mine.actor:IsValid()
        end
        if not same and self.asked_hands ~= look then
            if hold(look.hands, now) then self.asked_hands = look end
        end
        for i, hand in ipairs(look.hands) do
            local mine = self.hands[i]
            if mine and mine.actor:IsValid() and mine.shown ~= (hand.shown and not self.hidden) then
                mine.shown = hand.shown and not self.hidden
                mine.actor:SetActorHiddenInGame(not mine.shown)
                -- The game shows the keyblade with an effect of its own; here it would stay invisible.
                local mesh = mine.actor.MyMesh
                if mesh and mesh:IsValid() then mesh:SetVisibility(mine.shown, true) end
            end
        end
        return self.body == look.body
    end

    -- In the scenes there is only one Sora. Some of them show everyone again, so the body itself is asked.
    function self:hide(hidden)
        if not body:IsValid() or self.hidden == hidden and body.bHidden == hidden then return end
        self.hidden = hidden
        body:SetActorHiddenInGame(hidden)
        for _, hand in ipairs(self.hands) do hand.shown = nil end
    end

    -- `look` says if their game is stopped: they wait standing on the ground, and not in the middle of a jump.
    function self:show(state, look, now)
        if look and look.paused and look.floor then
            local since = self.stopped or now
            self.stopped = since
            local part = math.min(1, (now - since) / 0.35)
            state.z, state.speed = state.z + (look.floor - state.z) * part * part, 0
            state.parts = { FullBody = { clip = STILL, turn = -1, rate = 1, loop = true, at = 0 } }
        else
            self.stopped = nil
        end
        puppet.move(body, self.last, state, self)
    end

    function self:remove()
        let_go()
        if body:IsValid() then body:K2_DestroyActor() end
    end

    return self
end

return puppet
