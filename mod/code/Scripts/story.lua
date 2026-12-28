-- The story, together. What one advances reaches the other and never takes them back, and a scene is
-- seen by both if both are in that part of the map.
local sora, loader, flags = require("sora"), require("loader"), require("flags")

local ALL, MARK, SCENE, ITEM = 64, 65, 66, 67
local EACH = 24 -- flags looked at in each frame
local CALM = 4 -- seconds after a scene before touching the story: the one here may still have to look at it
local GIFT = 20 -- seconds that the game has to give its own reward
local BACK = 2 -- seconds standing after a fall until it is left behind
local WAIT, LONG = 1.2, 1 -- seconds: for the scene to begin here by itself, and that it must last to call the other one

local names, count = {}, 0
for _, name in ipairs(flags.steps) do names[#names + 1] = { name = name, step = true } end
for _, name in ipairs(flags.marks) do names[#names + 1] = { name = name, gift = name:find("VBONUS") or name:find("GET_") } end
count = #names

local function game() return loader.find("/Script/TresGame.Default__TresGameBlueprintLibrary") end

-- What the game gives in the story. The hook stays for good, so it is only put once.
local function listen()
    if _G.GummiMultiItems then return end
    _G.GummiMultiItems = {}
    local function got(name)
        local list = _G.GummiMultiItems
        if name ~= "None" and #list < 100 then list[#list + 1] = name end
    end
    local where = "/Script/TresGame.TresGameBlueprintLibrary:"
    pcall(RegisterHook, where .. "WaitBPTresGetKeyitem", function(_, _, _, name) got(name:get():ToString()) end)
end

-- `rules` are the ones of the host.
return function(send, rules)
    local self = { sent = 0, taken = 0, gifts = 0, calls = 0 }
    local known, pending, at, whole = {}, {}, 0, false
    local place, settled, scene_since, told, last_scene = nil, 0, nil, false, -99
    local call, before, heard
    -- What the friend has, and the fall: continuing takes this game back to its last save, and the
    -- friend may have won in the meantime.
    local theirs, down, ahead, risen_at = {}, false, false, nil
    listen()

    local function read(library, i)
        local flag = names[i]
        flag.key = flag.key or FName(flag.name)
        if flag.step then return library:GetGameFlag(flag.key) end
        return library:GetGameFlagBoolean(flag.key) and 1 or 0
    end

    -- In pieces, because a message does not carry more than 1100 bytes.
    local function send_all()
        local out = {}
        for i = 1, count do
            if known[i] ~= 0 then out[#out + 1] = string.pack("<I2i4", i, known[i]) end
            if #out == 150 then
                send(string.char(ALL) .. table.concat(out), true)
                out = {}
            end
        end
        send(string.char(ALL) .. table.concat(out), true) -- shorter, even empty: there are no more
    end

    local function give(library, name)
        local pawn = sora.pawn()
        if pawn then
            library:BP_TresGetVictoryBonus(pawn, FName(name), true)
            self.gifts = self.gifts + 1
        end
        return pawn ~= nil
    end

    local gift_at = 0
    local function apply(now, library, together)
        for i, one in pairs(pending) do
            local flag, mine = names[i], known[i]
            if mine == one.value or one.value < mine and one.whole then
                pending[i] = nil
            elseif flag.gift and one.value == 1 then
                -- A fight won together gives its reward in both games.
                if now - one.since > (together and GIFT * 3 or GIFT) and now - gift_at > 1 and give(library, flag.name) then
                    gift_at = now
                    library:SetGameFlagBoolean(flag.key, true)
                    known[i], pending[i] = 1, nil
                end
            else
                if flag.step then library:SetGameFlag(flag.key, one.value) else library:SetGameFlagBoolean(flag.key, one.value == 1) end
                known[i], pending[i] = one.value, nil
                self.taken = self.taken + 1
            end
        end
    end

    local items = {}
    local function hand_over(now, library)
        local pawn = sora.pawn()
        if not pawn or now - gift_at < 1 then return end
        for name, since in pairs(items) do
            if now - since > GIFT then
                items[name], gift_at = nil, now
                if not library:BP_TresHaveItem(pawn, FName(name)) then
                    library:BP_TresGetItem(pawn, FName(name), 1, true)
                    self.gifts = self.gifts + 1
                end
                return
            end
        end
    end

    -- In each frame, also while loading: `fallen` is whether the character is down, and `alive` whether
    -- there is one standing. What the friend won is written again as soon as the save takes it away, so
    -- that the map finds the fight already over. Returns true once, when back from a fight that is over.
    function self:fall(now, fallen, alive)
        if fallen then
            if not down then ahead = false end
            down, risen_at = true, nil
        elseif not down then
            return false
        end
        settled, before = now, nil
        if ahead then
            local library = game()
            for i, value in pairs(library and theirs or {}) do
                local flag = names[i]
                if not flag.gift then
                    local mine = read(library, i)
                    if flag.step and mine < value then library:SetGameFlag(flag.key, value)
                    elseif not flag.step and mine ~= value and value == 1 then library:SetGameFlagBoolean(flag.key, true) end
                    known[i] = math.max(mine, value)
                    if pending[i] and pending[i].value <= known[i] then pending[i] = nil end
                end
            end
        end
        if fallen or not alive then
            risen_at = nil
            return false
        end
        risen_at = risen_at or now
        if now - risen_at < BACK then return false end
        down = false
        local over = ahead
        ahead = false
        return over
    end

    -- `friend` is what is known of the other one: whether they are here, and in a scene.
    function self:update(now, connected, safe, here, scene, me, friend_scene)
        local library = game()
        local current = sora.place()
        -- Arriving is shown like a scene, but it is not one.
        if current ~= place then place, settled, before, call = current, now, nil, nil end
        if scene then
            last_scene = now
            scene_since = scene_since or now
            if here and not told and now - scene_since > LONG and before then
                told = true
                if not friend_scene and (not rules or rules.on("scenes")) then send(string.pack("<Bfff", SCENE, before.x, before.y, before.z), true) end
            end
        else
            scene_since, told, before = nil, false, me and { x = me.x, y = me.y, z = me.z } or before
        end
        if friend_scene and here then last_scene = now end
        if not library or not me then return end

        -- They are in a scene and this one is not: to where it began, and the map does the rest.
        if call and (scene or not here or now - call.since > 10) then call = nil end
        if call and now - call.since > WAIT then
            local pawn = sora.pawn()
            if pawn then
                pawn:K2_SetActorLocation({ X = call.x, Y = call.y, Z = call.z }, false, {}, true)
                self.calls = self.calls + 1
            end
            call = nil
        end

        local playing = not scene and now - settled > 3
        for _ = 1, EACH do
            at = at % count + 1
            local value = read(library, at)
            local old = known[at]
            known[at] = value
            if connected and whole and old and value ~= old then
                -- Going back is part of the story only while playing: a retry goes back too.
                if value > old or (playing and not names[at].step) then
                    send(string.pack("<BI2i4", MARK, at, value), true)
                    self.sent = self.sent + 1
                end
            end
        end
        if not connected then
            whole = false
        elseif not whole and known[count] then
            whole = true
            send_all()
        end
        local gifts = _G.GummiMultiItems
        while #gifts > 0 do
            local name = table.remove(gifts, 1)
            if connected then send(string.char(ITEM) .. name, true) end
        end
        if safe and (not rules or rules.on("story")) and known[count] and playing and now - last_scene > CALM then
            apply(now, library, here)
            hand_over(now, library)
        end
    end

    function self:take(data, now)
        local kind = data:byte(1)
        if kind < ALL or kind > ITEM then return false end
        if kind == ALL then
            heard = #data < 1 + 150 * 6
            for i = 2, #data - 5, 6 do
                local which, value = string.unpack("<I2i4", data, i)
                if names[which] then
                    pending[which] = { value = value, since = now, whole = true }
                    theirs[which] = value
                end
            end
        elseif kind == MARK then
            local _, which, value = string.unpack("<BI2i4", data)
            if names[which] then
                pending[which] = { value = value, since = now, whole = names[which].step }
                theirs[which] = value
                if down and value > 0 and (names[which].step or not names[which].gift) then ahead = true end
            end
        elseif kind == SCENE then
            local _, x, y, z = string.unpack("<Bfff", data)
            call = { x = x, y = y, z = z, since = now }
        elseif kind == ITEM then
            items[data:sub(2)] = now
        end
        return true
    end

    function self:clear() pending, items, theirs, call, whole, heard = {}, {}, {}, nil, false, false end
    -- The story of the other one is already here. Without it, a place of a later part would be
    -- entered, and saved, with a story that has not reached it: the game cannot open that afterwards.
    function self:ready()
        if not heard then return false end
        for i in pairs(pending) do if not names[i].gift then return false end end
        return true
    end
    function self:waiting()
        local left = 0
        for _ in pairs(pending) do left = left + 1 end
        return left
    end
    return self
end
