-- Reads what the player's character is doing. Everything is checked before asking it anything: a
-- question to an empty object closes the game.
local loader = require("loader")
local PARTS = { FullBody = true, Face = true, Mouth = true }
local BODY = "/Game/Character/pc/p_ex001/anm/p_ex001_AnimSet.p_ex001_AnimSet"
local SMALL = "/Game/Character/pc/p_ex005/anm/p_ex005_AnimSet.p_ex005_AnimSet"

local sora = {}
local pawn, keys, turns, library

-- The game makes another controller when Sora changes and leaves the old one without character.
local function find()
    if pawn and pawn:IsValid() and pawn.Controller:IsValid() then return pawn end
    pawn = nil
    for _, controller in ipairs(FindAllOf("TresPlayerControllerSora") or {}) do
        if controller:IsValid() and controller.Pawn:IsValid() then pawn = controller.Pawn end
    end
    turns = {}
    return pawn
end

-- The catalogues of the game give a short name to each animation. The mixtures (running, turning)
-- can only be asked for by that name, and "~" marks them.
local function add_names(keys, set)
    if not set or not set:IsValid() then return end
    local list = set.Anims
    for i = 1, #list do
        local entry = list[i]
        if entry.AnimData:IsValid() then
            local file = entry.AnimData:GetFullName()
            if not keys[file] then keys[file] = (file:find("^BlendSpace") and "~" or "") .. entry.AnimName:ToString() end
        end
    end
end

-- The big catalogue may not be loaded yet when a new game begins: it is looked for until it is.
local complete, asked_at = false, -1
local function short_names()
    if complete or keys and os.clock() - asked_at < 1 then return end
    keys, asked_at = {}, os.clock()
    for _, path in ipairs({ SMALL, BODY }) do
        local set = StaticFindObject(path)
        complete = set ~= nil and set:IsValid()
        add_names(keys, set)
    end
end

-- The names of any other character, once for each kind.
local kinds = {}
function sora.names(anim)
    local kind = anim:GetClass():GetFullName()
    if not kinds[kind] then
        local names = {}
        for _, sets in ipairs({ anim.MyAnimSets, anim.m_SubAnimSets, anim.m_AppendAnimSetList, anim.m_WorldAppendAnimSetList }) do
            for i = 1, #sets do add_names(names, sets[i]) end
        end
        if next(names) == nil then return names end
        kinds[kind] = names
    end
    return kinds[kind]
end

-- What any character is doing. `turns` is the memory of the one who asks, one for each character.
function sora.body(p, turns, keys)
    local place, look, speed = p:K2_GetActorLocation(), p:K2_GetActorRotation(), p:GetVelocity()
    local body = { x = place.X, y = place.Y, z = place.Z, yaw = look.Yaw, parts = {},
        speed = math.sqrt(speed.X * speed.X + speed.Y * speed.Y) }
    if not p.MyMesh:IsValid() then return body end
    local anim = p.MyMesh:GetAnimInstance()
    if not anim:IsValid() then return body end
    keys = keys or sora.names(anim)
    anim.m_LastPlayedInfo:ForEach(function(key, value)
        local name, file = key:get():ToString(), value:get().m_pAsset
        if not PARTS[name] or not file:IsValid() then return end
        local slot, full = FName(name), file:GetFullName()
        local clip = name == "FullBody" and keys[full] or full
        -- A transformed keyblade has mixtures of its own (RunLoopB3), that the body of the other
        -- game cannot play: the usual one takes their place.
        local usual = clip:match("^BlendSpace.*%.([%a_]+)%d*$")
        if usual then clip = "~" .. usual end
        local part = { at = anim:SQEX_AnimGetCurrentTime(slot), rate = anim:SQEX_AnimGetCurrentPlayRate(slot), loop = anim:SQEX_IsAnimLoop(slot),
            clip = clip }
        -- The same animation again is another turn of it.
        local before = turns[name] or { turn = 0 }
        local again = before.clip ~= part.clip or (not part.loop and part.at + 0.05 < before.at)
        part.turn = again and before.turn + 1 or before.turn
        turns[name] = part
        body.parts[name] = part
    end)
    return body
end

-- Returns nil when there is no character.
function sora.read()
    local p = find()
    if not p then return nil end
    short_names()
    return sora.body(p, turns, keys)
end

function sora.pawn() return find() end

-- Whether the game of this one is stopped, by its menu or by the help.
function sora.paused()
    local p = find()
    return p ~= nil and loader.find("/Script/Engine.Default__GameplayStatics"):IsGamePaused(p)
end

local WALKING, SWIMMING = 1, 4 -- ways of moving of the engine
-- Where the feet would be if the character came down now, or nil if they swim or there is nothing below.
function sora.floor()
    local p = find()
    local way = p and p.MyMovement:IsValid() and p.MyMovement.MovementMode
    if not way or way == SWIMMING then return nil end
    local at = p:K2_GetActorLocation()
    if way == WALKING then return at.Z end
    local hit = {}
    local found = loader.find("/Script/Engine.Default__KismetSystemLibrary"):LineTraceSingle(p, at, { X = at.X, Y = at.Y, Z = at.Z - 6000 },
        0, false, { p }, 0, hit, true, { R = 0, G = 0, B = 0, A = 0 }, { R = 0, G = 0, B = 0, A = 0 }, 0)
    return found and hit.ImpactPoint and hit.ImpactPoint.Z or nil
end

local function path_of(object) return object:GetFullName():match("(%S+)$") end

-- What is seen of the character: body, what is in the hands, and whether a scene is on.
-- Everything is a path of the game, so that the other one can have the same.
function sora.look()
    local p = find()
    if not p or not p.MyMesh:IsValid() or not p.MyMesh.SkeletalMesh:IsValid() then return nil end
    local anim = p.MyMesh:GetAnimInstance()
    if not anim:IsValid() then return nil end
    library = library or StaticFindObject("/Script/TresGame.Default__TresGameBlueprintLibrary")
    local look = { body = path_of(p.MyMesh.SkeletalMesh), anim = path_of(anim:GetClass()), scene = library:TresIsCinematicMode(p),
        hidden = p.bHidden or not p.MyMesh:IsVisible(), hands = {} }
    local equipment = p.MyEquipment
    if equipment:IsValid() then
        local held = equipment.m_WeaponEquips
        for i = 1, math.min(#held, 4) do
            local weapon = held[i]
            if weapon:IsValid() then
                local root = weapon:K2_GetRootComponent()
                local socket = root:IsValid() and root:GetAttachSocketName():ToString() or "None"
                -- Where it is kept while it is not used is not shown.
                look.hands[#look.hands + 1] = { kind = path_of(weapon:GetClass()), socket = socket, shown = sora.weapon_shown(weapon) }
            end
        end
    end
    return look
end

-- The game hides the weapon by its mesh, not by the weapon itself.
function sora.weapon_shown(weapon)
    if weapon.bHidden then return false end
    local mesh = weapon.MyMesh
    return not mesh or not mesh:IsValid() or mesh:IsVisible()
end

local world_at, world_name, world_path
-- The map where the character is.
function sora.place()
    local p = find()
    local world = p and p:GetWorld()
    if not world or not world:IsValid() then return nil end
    -- Asked several times in each frame, and it only changes with the world.
    local address, name = world:GetAddress(), world:GetFName():ToString()
    if address ~= world_at or name ~= world_name then
        world_at, world_name, world_path = address, name, world:GetFullName():match("(%S+)$")
    end
    return world_path
end

return sora
