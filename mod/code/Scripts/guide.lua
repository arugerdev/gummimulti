-- While playing: tells what happens with the friend, in the window of the game, and takes this Sora to
-- where the friend is. What can be chosen is in the pause menu.
local sora, loader, words_for = require("sora"), require("loader"), require("words")

local SHOWN = 5 -- seconds of a notice
local ARRIVED = 1 -- seconds playing in the map before looking for the friend
local PATIENCE = 60 -- seconds for the trip
local ZONES = {
    ca = { 2, 4, 5 }, tt = { 1 }, bx = { 1, 2, 3 }, mi = { 1, 2, 3, 4 }, ts = { 1, 2 }, he = { 1, 2, 3 }, ra = { 1, 2 },
    fz = { 1, 2 }, po = { 1 }, kg = { 1, 2 }, bt = { 1 }, dp = { 1 },
}

-- The path to open and the world, only for the maps that can be entered on foot: a wrong one closes the game.
-- Not dw_01, bt_07, rg_01 or rg_03: the game closes by itself when they are entered like this, also without the mod.
-- Not ca_01 or ew_01 either: one of each ten times or so the game waits for ever for something it loads there.
local function zone(place)
    local path, world, number = (place or ""):match("^(/Game/Levels/%a%a/(%a%a)_(%d%d)/%a%a_%d%d)%.")
    if not path or path:sub(-5) ~= world .. "_" .. number then return end
    for _, known in ipairs(ZONES[world] or {}) do
        if known == tonumber(number) then return path, world end
    end
end

-- A step behind the friend, or less if there is a wall: the second move stops at what it finds.
local function beside(pawn, friend)
    pawn:K2_SetActorLocation({ X = friend.x, Y = friend.y, Z = friend.z + 20 }, false, {}, true)
    local yaw = math.rad(friend.yaw or 0)
    pawn:K2_SetActorLocation({ X = friend.x - 130 * math.cos(yaw), Y = friend.y - 130 * math.sin(yaw), Z = friend.z + 20 }, true, {}, true)
end

local function game() return loader.find("/Script/TresGame.Default__TresGameBlueprintLibrary") end

return function(session, name_of, ready, rules)
    local self = { trips = 0, said = 0 }
    local words
    local queue, shown_until = {}, 0
    local with, where, trip, wanted = {}, nil, nil, nil
    local their_place, their_state

    local function language()
        if not words then
            local ok, culture = pcall(function()
                return loader.find("/Script/Engine.Default__KismetInternationalizationLibrary"):GetCurrentLanguage():ToString()
            end)
            words = words_for(nil, ok and culture or nil)
        end
        return words
    end

    local function notice(text, ...) queue[#queue + 1] = select("#", ...) > 0 and text:format(...) or text end

    self.words = language
    -- With a notice on the screen the game does not open its menu.
    function self:showing(now) return now < shown_until end
    function self:tell(text) notice(text) end
    -- One that cannot wait, also in the middle of a scene.
    function self:now(text)
        shown_until = os.clock() + SHOWN + 0.5
        game():TresUI_OpenTextWindow(400, 60, 880, 130, text, true, SHOWN)
    end

    -- Whether one can go with the friend, and the reason in a phrase.
    function self:way()
        local w = language()
        local menu, who = w.menu, name_of(session.partner)
        if rules and not rules.on("travel") then return false, menu.no_travel:format(who) end
        if not their_place then return false, menu.no_place:format(who) end
        if their_place == sora.place() then return true, menu.here:format(who) end
        local path, world = zone(their_place)
        if not path then return false, menu.no_way:format(who) end
        if ready and not ready() then return false, menu.no_story:format(who) end
        return true, menu.there:format(who, w.guide.worlds[world])
    end
    function self:go() if session.partner and not trip and self:way() then wanted = true end end

    -- `place` is the map of the friend and `friend` their state if it is this one.
    function self:update(now, playing, place, friend)
        their_place, their_state = place, friend
        if not playing then return end
        local text = language().guide

        for who, state in pairs(session.with) do
            if with[who] ~= state then
                if state == "asking" then notice(text.asking, name_of(who))
                elseif state == "together" then notice(with[who] == "back" and text.again or text.together, name_of(who))
                elseif state == "back" then notice(text.back, name_of(who))
                elseif state == "left" and with[who] then notice(text.left, name_of(who)) end
                with[who] = state
            end
        end
        for who in pairs(with) do if session.with[who] == nil then with[who] = nil end end

        local partner, here = session.partner, sora.place()
        if not partner then where = nil end
        if partner and place and place ~= where then
            where = place
            local path, world = zone(place)
            if place ~= here and path then notice(text.away, name_of(partner), text.worlds[world]) end
        end

        if trip then
            -- The friend, or this one, may have gone on to another place.
            if now - trip.since > PATIENCE or not partner or place and place ~= trip.place or here ~= trip.place and here ~= trip.from then
                trip = nil
            elseif here == trip.place then
                trip.arrived = trip.arrived or now
                local pawn = now - trip.arrived > ARRIVED and friend and sora.pawn()
                if pawn then
                    beside(pawn, friend)
                    trip = nil
                end
            end
        end

        if wanted and partner and not trip then
            if place == here then
                local pawn = friend and sora.pawn()
                if pawn then beside(pawn, friend) end
            elseif self:way() then
                trip = { place = place, from = here, since = now }
                self.trips = self.trips + 1
                -- The jump of the game stays in black without one of its doors.
                loader.find("/Script/Engine.Default__GameplayStatics"):OpenLevel(FindFirstOf("PlayerController"), FName((zone(place))), true, "")
            end
        end
        wanted = nil

        -- In the menu they are told in the menu.
        if self.aside and #queue > 0 and self.aside(queue[1]) then table.remove(queue, 1) end
        if #queue > 0 and now > shown_until then
            shown_until = now + SHOWN + 0.5
            self.said = self.said + 1
            game():TresUI_OpenTextWindow(400, 60, 880, 130, table.remove(queue, 1), true, SHOWN)
        end
    end
    return self
end
