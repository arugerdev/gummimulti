-- Things of the game that may not be in this world yet, by their path.
--
-- UE4SS can only find what the game has already loaded. The game itself can make a character from
-- its path, loading what it needs without stopping: that one is a sample, far away, and is removed.
local FAR, AGAIN, PATIENCE = 90000, 3, 15
local FLAT = { Pitch = 0, Yaw = 0, Roll = 0 }

local TRIES = 4 -- times that something is asked for before leaving it
-- Seconds without looking again for what was not there: looking for something that is not loaded
-- goes through everything that is, and takes up to 45 ms.
local REST, GIVEN_UP = 0.5, 20

local loader = { asked = {}, tried = {}, count = 0, tries = TRIES }
local samples = {}

-- Still to be loaded, or on its way out: making something with it closes the game.
local HALF = 0x400 | 0x1000 | 0x2000 | 0x8000 | 0x10000
local HALF_INSIDE = 1 << 27 | 1 << 28 | 1 << 29
local function whole(object)
    return object:IsValid() and not object:HasAnyFlags(HALF) and not object:HasAnyInternalFlags(HALF_INSIDE)
end

-- What belongs to the program itself never goes away, so it is looked for only once.
local fixed = {}
local function find(path)
    if fixed[path] then return fixed[path] end
    local found = StaticFindObject(path)
    found = found and whole(found) and found or nil
    if found and path:sub(1, 8) == "/Script/" then fixed[path] = found end
    return found
end
loader.find, loader.whole = find, whole

local missed = {}
local function seek(path, now)
    if now < (missed[path] or 0) then return nil end
    local found = find(path)
    missed[path] = not found and now + ((loader.tried[path] or 0) >= TRIES and GIVEN_UP or REST) or nil
    return found
end

local function clean()
    for path in pairs(samples) do
        for _, actor in ipairs(FindAllOf(path:match("[^.]+$")) or {}) do
            if actor:IsValid() then
                local place = actor:K2_GetActorLocation()
                if place.Z > FAR / 2 then
                    actor:K2_DestroyActor()
                    samples[path] = nil
                end
            end
        end
    end
end

local function ask(path, near, now)
    loader.asked[path], loader.count = now, loader.count + 1
    local place = near:K2_GetActorLocation()
    find("/Script/TresGame.Default__TresGameBlueprintLibrary"):TresSpawnActorFromClassPath(near,
        { Linkage = 0, UUID = 7000 + loader.count, ExecutionFunction = FName("None"), CallbackTarget = near }, {}, path,
        { X = place.X, Y = place.Y, Z = FAR }, FLAT, 1, nil, true)
end

-- A shape, clothes or a movement, or nil while it is on its way. It is asked for in the same way as
-- a character and, as it is not one, the game loads it and makes nothing.
function loader.thing(path, near, now)
    local found = seek(path, now)
    if found then
        loader.tried[path] = nil
        return found
    end
    local tried = loader.tried[path] or 0
    if not path:find("^/Game/") or path:find("^/Game/Levels/") or path:find("^/Game/Maps/") or path:find("_C$") or tried >= TRIES or now - (loader.asked[path] or -AGAIN) < AGAIN then return nil end
    loader.tried[path] = tried + 1
    ask(path, near, now)
    return nil
end

-- The class of a character or a weapon, or nil while it is on its way. `near` is any actor of the world.
function loader.class(path, near, now)
    if next(samples) then clean() end
    local found = seek(path, now)
    -- If it was asked for, the sample says that everything it needs is here too.
    if found and samples[path] and now - loader.asked[path] < PATIENCE then return nil end
    if found and whole(found:GetCDO()) then return found end
    if not path:find("^/Game/Blueprints/") or now - (loader.asked[path] or -AGAIN) < AGAIN then return nil end
    samples[path] = true
    ask(path, near, now)
    return nil
end

return loader
