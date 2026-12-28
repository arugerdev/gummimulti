-- What is seen around a Sora and is not in the movement: the sparks of the blows, the lights that stay on
-- the body or on the weapon, and the things that they hold in some animations.
local sora, loader = require("sora"), require("loader")

local SPARK, WORN, HELD = 104, 105, 106
local LOOK, STAYS = 0.15, 0.3 -- seconds between looks at the body, and from when on a light is one that stays
local NEAR = 2500 -- sparks further than this from Sora are not theirs
local MOST = 12 -- lights and things at once
local FLAT, WORLD, SNAP = { Pitch = 0, Yaw = 0, Roll = 0 }, 0, 2
local PARTICLES, SKELETAL, STATIC = "/Script/Engine.ParticleSystemComponent", "/Script/Engine.SkinnedMeshComponent", "/Script/Engine.StaticMeshComponent"

return function(send)
    local self = { sent = 0, made = 0, lights = 0, things = 0 }
    local active, turn, looked_at = {}, 0, 0
    local since, told_worn, told_held = {}, "", ""
    local worn, held = {}, {} -- what the friend has: a list of descriptions
    local lights, things, dressed = {}, {}, nil -- what has been made for them here, and on which body

    local function path_of(object) return object:GetFullName():match("(%S+)$") end
    local function pooled(owner)
        return owner:IsValid() and (owner:IsA("/Script/TresGame.TresEmitterPool") or owner:IsA("/Script/TresGame.TresEmitterPoolChild"))
    end

    -- The sparks of the weapons of Sora begin with "vw_so". The rest are already made by the copies.
    local function sparks(me)
        local now_active = {}
        for _, one in ipairs(FindAllOf("ParticleSystemComponent") or {}) do
            if one:IsValid() and one.bIsActive and one.Template:IsValid() then
                local address, template = one:GetAddress(), one.Template:GetAddress()
                now_active[address] = template
                if active[address] ~= template and pooled(one:GetOwner()) and one.Template:GetFName():ToString():sub(1, 5) == "vw_so" then
                    local at, look = one:K2_GetComponentLocation(), one:K2_GetComponentRotation()
                    if math.abs(at.X - me.x) < NEAR and math.abs(at.Y - me.y) < NEAR and math.abs(at.Z - me.z) < NEAR then
                        self.sent = self.sent + 1
                        send(string.pack("<Bs2ffffff", SPARK, path_of(one.Template), at.X, at.Y, at.Z, look.Pitch, look.Yaw, look.Roll))
                    end
                end
            end
        end
        active = now_active
    end

    -- The body is 0 and the weapons, their number.
    local function meshes(pawn)
        local list, weapons = { [0] = pawn.MyMesh }, {}
        if pawn.MyEquipment:IsValid() then
            local equips = pawn.MyEquipment.m_WeaponEquips
            for i = 1, math.min(#equips, 4) do
                local weapon = equips[i]
                if weapon:IsValid() then
                    weapons[weapon:GetAddress()] = true
                    if weapon.MyMesh and weapon.MyMesh:IsValid() then list[i] = weapon.MyMesh end
                end
            end
        end
        return list, weapons
    end

    -- In whole units: the place moves a little by itself.
    local function round(value) return math.floor(value + 0.5) end

    local function mesh_of(part)
        if not part:IsVisible() then return nil end
        if part:IsA(SKELETAL) then return part.SkeletalMesh, 1 end
        if part:IsA(STATIC) then return part.StaticMesh, 2 end
    end

    local function body(pawn, now)
        local list, weapons = meshes(pawn)
        local seen, lit, carried = {}, {}, {}
        local mine = pawn:GetAddress()
        for number, mesh in pairs(list) do
            local parts = mesh.AttachChildren
            for i = 1, math.min(#parts, 80) do
                local part = parts[i]
                if part and part:IsValid() then
                    if part:IsA(PARTICLES) then
                        if part.bIsActive and part.Template:IsValid() then
                            local key = string.pack("<Bs2s1", number, path_of(part.Template), part:GetAttachSocketName():ToString())
                            seen[key] = since[key] or now
                            if now - seen[key] >= STAYS and #lit < MOST then lit[#lit + 1] = key end
                        end
                    elseif number == 0 then
                        local owner = part:GetOwner()
                        if owner:IsValid() and owner:GetAddress() ~= mine and not weapons[owner:GetAddress()] and not owner.bHidden then
                            -- The mesh may be the root of the thing or hang from it.
                            local shape, kind = mesh_of(part)
                            local from = part
                            local below = part.AttachChildren
                            for j = 1, math.min(#below, 6) do
                                if shape then break end
                                if below[j] and below[j]:IsValid() then shape, kind = mesh_of(below[j]) from = below[j] end
                            end
                            if shape and shape:IsValid() and #carried < MOST then
                                local at, look, size = part.RelativeLocation, part.RelativeRotation, from:K2_GetComponentScale()
                                carried[#carried + 1] = string.pack("<Bs2s1hhhhhhH", kind, path_of(shape), part:GetAttachSocketName():ToString(),
                                    round(at.X), round(at.Y), round(at.Z), round(look.Pitch), round(look.Yaw), round(look.Roll), round(math.min(size.X, 100) * 100))
                            end
                        end
                    end
                end
            end
        end
        since = seen
        table.sort(lit)
        table.sort(carried)
        local all = table.concat(lit)
        if all ~= told_worn then
            told_worn = all
            send(string.char(WORN) .. all, true)
        end
        all = table.concat(carried)
        if all ~= told_held then
            told_held = all
            send(string.char(HELD) .. all, true)
        end
    end

    -- Whether the body of the friend already has this light by itself, because of its animation.
    local function has(mesh, template)
        local parts = mesh.AttachChildren
        for i = 1, math.min(#parts, 80) do
            local part = parts[i]
            if part and part:IsValid() and part:IsA(PARTICLES) and part.bIsActive and part.Template:IsValid() and part.Template:GetAddress() == template:GetAddress() then
                return true
            end
        end
        return false
    end

    local function remove()
        for _, light in pairs(lights) do if light:IsValid() then light:Deactivate() end end
        for _, thing in pairs(things) do if thing:IsValid() then thing:K2_DestroyActor() end end
        lights, things = {}, {}
    end

    local function wear(friend, now)
        local actor = friend:actor()
        if dressed ~= actor:GetAddress() then
            lights, things, dressed = {}, {}, actor:GetAddress()
        end
        for key, light in pairs(lights) do
            if not worn[key] or not light:IsValid() then
                if light:IsValid() then light:Deactivate() end
                lights[key] = nil
            end
        end
        for key, one in pairs(worn) do
            if not lights[key] then
                local mesh = one.number == 0 and actor.MyMesh or friend.hands[one.number] and friend.hands[one.number].actor:IsValid() and friend.hands[one.number].actor.MyMesh
                local template = mesh and mesh:IsValid() and loader.thing(one.path, actor, now)
                if template and not has(mesh, template) then
                    local light = loader.find("/Script/Engine.Default__GameplayStatics"):SpawnEmitterAttached(template, mesh, FName(one.socket),
                        { X = 0, Y = 0, Z = 0 }, FLAT, SNAP, true, 0, actor)
                    if light and light:IsValid() then
                        lights[key] = light
                        self.lights = self.lights + 1
                    end
                end
            end
        end
        for key, thing in pairs(things) do
            if not held[key] or not thing:IsValid() then
                if thing:IsValid() then thing:K2_DestroyActor() end
                things[key] = nil
            end
        end
        for key, one in pairs(held) do
            local shape = not things[key] and loader.thing(one.path, actor, now)
            if shape then
                local kind = loader.find(one.kind == 1 and "/Script/Engine.SkeletalMeshActor" or "/Script/Engine.StaticMeshActor")
                local thing = actor:GetWorld():SpawnActor(kind, actor:K2_GetActorLocation(), FLAT)
                if thing and thing:IsValid() then
                    local mesh = one.kind == 1 and thing.SkeletalMeshComponent or thing.StaticMeshComponent
                    if one.kind == 1 then
                        mesh:SetSkeletalMesh(shape, true)
                    else
                        mesh.Mobility = 2
                        mesh:SetStaticMesh(shape)
                    end
                    thing:SetActorEnableCollision(false)
                    thing:K2_AttachToComponent(actor.MyMesh, FName(one.socket), SNAP, SNAP, WORLD + 1, false)
                    thing:K2_SetActorRelativeLocation(one.at, false, {}, false)
                    thing:K2_SetActorRelativeRotation(one.look, false, {}, false)
                    thing:SetActorScale3D({ X = one.size, Y = one.size, Z = one.size })
                    things[key] = thing
                    self.things = self.things + 1
                end
            end
        end
        for _, thing in pairs(things) do
            if thing.bHidden ~= friend.hidden then thing:SetActorHiddenInGame(friend.hidden) end
        end
    end

    -- `me` is what this Sora does, `friend` their body here and `here` whether both are in this map.
    function self:update(now, here, pawn, me, friend, scene)
        if not here or not pawn or not me then return end
        turn = turn + 1
        if turn % 3 == 0 then sparks(me) end
        if now - looked_at >= LOOK then
            looked_at = now
            -- In a scene both see the same.
            if scene then since = {} elseif pawn.MyMesh:IsValid() then body(pawn, now) end
            if friend and friend:alive() and friend:actor().MyMesh:IsValid() then wear(friend, now) end
        end
    end

    function self:take(data, now)
        local kind = data:byte(1)
        if kind == SPARK then
            local pawn = sora.pawn()
            if not pawn then return true end
            local _, path, x, y, z, a, b, c = string.unpack("<Bs2ffffff", data)
            local template = loader.thing(path, pawn, now)
            if template then
                self.made = self.made + 1
                loader.find("/Script/Engine.Default__GameplayStatics"):SpawnEmitterAtLocation(pawn, template, { X = x, Y = y, Z = z }, { Pitch = a, Yaw = b, Roll = c }, true)
            end
        elseif kind == WORN then
            worn = {}
            local at = 2
            while at <= #data do
                local from, one = at, {}
                one.number, one.path, one.socket, at = string.unpack("<Bs2s1", data, at)
                worn[data:sub(from, at - 1)] = one
            end
        elseif kind == HELD then
            held = {}
            local at = 2
            while at <= #data do
                local from, one = at, { at = {}, look = {} }
                one.kind, one.path, one.socket, one.at.X, one.at.Y, one.at.Z, one.look.Pitch, one.look.Yaw, one.look.Roll, one.size, at = string.unpack("<Bs2s1hhhhhhH", data, at)
                one.size = one.size / 100
                held[data:sub(from, at - 1)] = one
            end
        else
            return false
        end
        return true
    end

    -- A new connection or a new map: everything has to be told again.
    function self:again() since, told_worn, told_held, active = {}, "", "", {} end
    function self:clear()
        remove()
        worn, held = {}, {}
        self:again()
    end
    return self
end
