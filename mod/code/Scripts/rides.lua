-- The rides: what a friend is on when they use an attraction, or whoever they call to help.
--
-- The real ones cannot be made here: as soon as they appear, they take the player of this game for a
-- ride. So only their shape is shown, moving like theirs. Their hits arrive as hits.
local movement, sora, puppet, loader = require("movement"), require("sora"), require("puppet"), require("loader")

local RIDE, GONE = 56, 57
local PARTS = { "FullBody" }
local MOST = 4 -- at once: the tea cups are three
local LOOK, SEND, LOST, FAR = 0.1, 0.05, 1.5, 60000 -- seconds; and higher than this there are only samples

return function(send)
    local self = { errors = 0 }
    local ours, theirs = {}, {}
    local looked_at, sent_at = -1, 0

    local function path_of(object) return object:GetFullName():match("(%S+)$") end

    -- What it looks like, or nil if there is nothing to see. Whoever is inside the shooting ride does
    -- not see it, but the others do: that is why it does not matter whether the mesh is visible.
    local function look_of(ride)
        if ride.bHidden or not ride.MyMesh:IsValid() or not ride.MyMesh.SkeletalMesh:IsValid() then return nil end
        local anim = ride.MyMesh:GetAnimInstance()
        if not anim:IsValid() then return nil end
        return { body = path_of(ride.MyMesh.SkeletalMesh), anim = path_of(anim:GetClass()), hands = {} }
    end

    local function search()
        local seen = {}
        for _, ride in ipairs(FindAllOf("TresAccompanyPawnBase") or {}) do
            -- The ones that are not in use wait at the middle of the world.
            if loader.whole(ride) and not ride:IsActorBeingDestroyed() then
                local place = ride:K2_GetActorLocation()
                if (place.X ~= 0 or place.Y ~= 0 or place.Z ~= 0) and place.Z < FAR then seen[ride:GetAddress()] = ride end
            end
        end
        for slot, one in pairs(ours) do
            local still = seen[one.address]
            if still then
                seen[one.address] = nil
            else
                ours[slot] = nil
                send(string.char(GONE, slot), true)
            end
        end
        for address, ride in pairs(seen) do
            for slot = 1, MOST do
                if not ours[slot] then
                    ours[slot] = { ride = ride, address = address, writer = movement.writer(PARTS), turns = {} }
                    break
                end
            end
        end
    end

    local function remove(slot)
        local one = theirs[slot]
        theirs[slot] = nil
        if one and one.body then one.body:remove() end
    end

    -- `here`: the friend is in this same place. `path` is the class of the friend's body.
    function self:update(now, here, path)
        if not here then
            for slot in pairs(theirs) do remove(slot) end
            ours = {}
            return
        end
        if now - looked_at >= LOOK then
            looked_at = now
            search()
        end
        if now - sent_at >= SEND then
            sent_at = now
            for slot, one in pairs(ours) do
                local look = one.ride:IsValid() and not one.ride:IsActorBeingDestroyed() and look_of(one.ride)
                if look then
                    local head = string.char(RIDE, slot)
                    local data, names = one.writer:write(now, sora.body(one.ride, one.turns))
                    local seen = one.writer:look(look)
                    if seen then send(head .. seen, true) end
                    for _, name in ipairs(names) do send(head .. name, true) end
                    send(head .. data)
                end
            end
        end
        for slot, one in pairs(theirs) do
            local state = one.reader:now(now)
            if now - one.heard > LOST then
                remove(slot)
            elseif state and one.reader.look then
                if one.body and not one.body:alive() then one.body = nil end
                local near = not one.body and sora.pawn()
                local kind = near and loader.class(path, near, now)
                if kind then
                    one.body = puppet.create(near, kind, { X = state.x, Y = state.y, Z = state.z })
                    if one.body then
                        one.body.person = false
                        one.body:hide(true)
                    end
                end
                -- Until it has its shape it would be another Sora.
                if one.body and one.body:dress(one.reader.look, now) then
                    one.body:hide(false)
                    one.body:show(state)
                end
            end
        end
    end

    function self:take(data, now)
        local what, slot = data:byte(1, 2)
        if what ~= RIDE and what ~= GONE then return false end
        if not slot or slot < 1 or slot > MOST then return true end
        if what == GONE then
            remove(slot)
        else
            local one = theirs[slot] or { reader = movement.reader(PARTS) }
            theirs[slot], one.heard = one, now
            one.reader:take(data:sub(3), now)
        end
        return true
    end

    function self:clear()
        for slot in pairs(theirs) do remove(slot) end
        ours = {}
    end
    function self:shown()
        local count = 0
        for _, one in pairs(theirs) do if one.body and one.body.body then count = count + 1 end end
        return count
    end
    return self
end
