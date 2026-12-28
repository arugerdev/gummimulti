-- "Play with friends" in the title menu, with the buttons of the game.
--
-- The menu has seven buttons and a list with the option of each one. The game uses six at most on
-- Steam, so ours takes the second place and the others move down one. The game looks for its options
-- by their number, not by their place, so all of them keep working.
--
-- Ours opens the submenu of "Special", which already answers to the keyboard, the mouse and the pad;
-- while it is open its contents are ours.
local words_for = require("words")
local read_friends = require("friends")

local CLASS = "/Script/TresGame.TresUIP_Title"
local NEW_GAME, SPECIAL, NONE = 1, 7, 17 -- numbers of the options in the game's list
local OPENS_SPECIAL, DOES_NOTHING = 13, 64 -- what a button tells to the game when it is pressed
local PLACE = 2
local PLACES = 7
local ROWS = 6 -- of the submenu
local LONGEST = 28 -- letters of a name that fit in a button
local SETTLED = 0.3 -- seconds: the press that opens the submenu is not for a friend
local MAIN, SUB = 200, 300 -- the selection announces 201..207 and 301..306

local FLAG, NUMBER, TEXT = 2, 3, 6

local menu = {}
local title, words
local session -- nil without network
local ours_open = false
local last_main = 0
local friends, friends_state = {}, "missing"
local above = 0 -- friends before the first row
local row = 1 -- the selected one

local function number(value) return { ASType = NUMBER, ASInt = value } end
local function text(value) return { ASType = TEXT, ASString = value } end

-- An error must not leave the menu of the game half done: it is written once and the game goes on.
local said = {}
local function guarded(action, ...)
    local ok, result = pcall(action, ...)
    if ok then return result end
    if not said[tostring(result)] then
        said[tostring(result)] = true
        print("[GummiMulti] " .. tostring(result) .. "\n")
    end
end

local function alive() return title ~= nil and title:IsValid() and title.m_TitleMenu:IsValid() end

local function child(object, name)
    local found = object:GetMemberValue(name).ASObject
    return found and found:IsValid() and found or nil
end

local function button(place)
    local clip = child(title.m_TitleMenu, "titleButton" .. place)
    return clip and child(clip, "titleButton")
end

local function sub_button(place)
    local clip = child(title.m_TitleSecondMenu, "titleButtonSub" .. place)
    return clip and child(clip, "titleButtonSub")
end

local function label(object) return object:GetMemberValue("label").ASString:ToString() end
local function state(object) return object:GetMemberValue("currentLabel").ASString:ToString() end

local function help(value)
    if title.m_TitleHelpText:IsValid() then title.m_TitleHelpText:SetMemberValue("text", text(value)) end
end

local function focus(index)
    if not alive() then return end
    local proxy = title.m_ASProxyUIComponent
    if proxy:IsValid() and proxy.m_ASObject:IsValid() then
        proxy.m_ASObject:Invoke("focusAnchor", { number(index) })
    end
end

local function short(name)
    local stop = utf8.len(name) and utf8.offset(name, LONGEST + 1)
    return stop and stop <= #name and name:sub(1, utf8.offset(name, LONGEST) - 1) .. "..." or name
end

-- What there is with a friend.
local function standing(friend)
    if not friend.steam then return "unknown" end
    return session and session.with[friend.steam] or "none"
end

-- An invitation is seen without opening the list.
local function headline()
    local with
    for _, friend in ipairs(friends) do
        local state = standing(friend)
        if state == "asking" then return words.invites:format(short(friend.name)), words.invites_help end
        if state == "together" or state == "back" then with = words.playing:format(short(friend.name)) end
    end
    local apart = not session or session.link.safe()
    return with or words.play, apart and words.play_help or words.not_apart
end

-- The game fills its list each time that the menu opens: ours goes in again.
-- Returns true if the selection has to move to another place.
local function insert()
    if not alive() then return false end
    local count = title.GMLength
    if count < PLACE or count >= PLACES or title.GMRoom < PLACES or title.GMCount ~= count then return false end
    local list = title.GMOptions
    if list[PLACE] ~= NEW_GAME then return false end

    local buttons, seen = {}, {}
    for place = 1, count + 1 do
        buttons[place] = button(place)
        if not buttons[place] then return false end
        seen[place] = {
            param = buttons[place]:GetMemberValue("userParam").ASInt,
            label = label(buttons[place]),
            selected = state(buttons[place]) == "select",
        }
    end
    words = words_for(seen[PLACE].label)

    title.GMLength = count + 1
    title.GMCount = count + 1
    for place = count, PLACE, -1 do
        list[place + 1] = list[place]
        buttons[place + 1]:SetMemberValue("userParam", number(seen[place].param))
        buttons[place + 1]:SetMemberValue("label", text(seen[place].label))
    end
    list[PLACE] = NONE
    buttons[PLACE]:SetMemberValue("userParam", number(OPENS_SPECIAL))
    buttons[PLACE]:SetMemberValue("label", text((headline())))
    ours_open = false

    -- If the menu was already on screen, it is one row longer and the selection moves with its option.
    local menu = state(title.m_TitleMenu)
    if menu == "loop" .. count or menu == "back" .. count then title.m_TitleMenu:GotoAndPlay("loop" .. count + 1) end
    for place = PLACE, count do
        if seen[place].selected then
            -- Not now: the game may be in the middle of selecting it.
            ExecuteInGameThread(function() guarded(focus, MAIN + place + 1) end)
            return true
        end
    end
    return false
end

-- On going back the game selects the option "Special": while ours is open, ours says that it is it.
local function claim(open)
    if ours_open == open then return end
    local list = title.GMOptions
    for place = 1, title.GMLength do
        if place == PLACE then
            list[place] = open and SPECIAL or NONE
        elseif list[place] == (open and SPECIAL or NONE) then
            list[place] = open and NONE or SPECIAL
        end
    end
    ours_open = open
end

local function nothing() return words.empty[friends_state] or words.empty.missing end

local function fill_submenu()
    for place = 1, ROWS do
        local button = sub_button(place)
        local friend = friends[above + place]
        local content = friend and short(friend.name) .. words.with[standing(friend)][1]
        if #friends == 0 and place == 1 then content = nothing()[1] end
        if button then
            button:SetVisible(content ~= nil)
            if content then
                button:SetMemberValue("enabled", { ASType = FLAG, ASBoolean = true })
                button:SetMemberValue("userParam", number(DOES_NOTHING))
                button:SetMemberValue("label", text(content))
            end
        end
    end
    if title.m_TitleSecondText:IsValid() then title.m_TitleSecondText:SetMemberValue("text", text(words.play)) end
end

-- The game writes what is in "Special" as it opens the submenu, and announces the selection some
-- frames later. This is looked at in every frame from our button, so that "Special" is never seen.
local function keep_ours()
    local first = sub_button(1)
    if not first or not title.m_TitleSecondText:IsValid() then return end
    local friend = friends[above + 1]
    local content = friend and short(friend.name) .. words.with[standing(friend)][1] or nothing()[1]
    if label(first) ~= content or title.m_TitleSecondText:GetMemberValue("text").ASString:ToString() ~= words.play then fill_submenu() end
end

local function submenu_help()
    local friend = friends[above + row]
    if not friend then return help(nothing()[2]) end
    local place = #friends > ROWS and words.place:format(above + row, #friends) or ""
    local state = standing(friend)
    local what = words.with[state][2]
    if not session or session.phase == "failed" then
        what = words.no_network
    elseif session.partner and session.partner ~= friend.steam and friend.steam then
        what = words.busy
    end
    help(place .. words.friend:format(friend.name, friend.handle) .. what)
end

-- The selection goes from the last row to the first one and back. With more friends than rows, that
-- is when the list moves.
local function move(to)
    local from, hidden = row, #friends - ROWS
    row = to
    if hidden <= 0 then return end
    local before = above
    if from == ROWS and to == 1 then
        above = above < hidden and above + 1 or 0
        if above > 0 then row = ROWS end
    elseif from == 1 and to == ROWS then
        above = above > 0 and above - 1 or hidden
        if above < hidden then row = 1 end
    end
    if above == before then return end
    fill_submenu()
    if row ~= to then ExecuteInGameThread(function() guarded(focus, SUB + row) end) end
end

local function selected(index)
    if not alive() or not words then return end
    if index > MAIN and index <= MAIN + PLACES then
        claim(false)
        last_main = index
        if index == MAIN + PLACE then help(select(2, headline())) end
    elseif index > SUB and index <= SUB + 6 and last_main == MAIN + PLACE then
        if not ours_open then
            claim(true)
            menu.refresh()
            above, row = 0, index - SUB
            fill_submenu()
        else
            move(index - SUB)
        end
        submenu_help()
    end
end

local function remind(index)
    if not alive() or not words then return end
    if index == MAIN + PLACE then help(select(2, headline())) elseif index > SUB and ours_open then submenu_help() end
end

function menu.refresh()
    friends_state, friends = read_friends()
    if session then session:know(friends) end
end

local function press(friend)
    if not session or not friend.steam then return end
    local state, who = standing(friend), friend.steam
    if state == "asking" then
        session:accept(who)
    elseif state == "calling" or state == "waiting" or state == "together" or state == "back" then
        session:leave(who)
    else
        session:invite(who)
    end
end

-- The game does not tell that our buttons have been pressed. It does turn its key to confirm and the
-- mouse button into the one of the pad.
local confirm, player
local function confirming()
    if not player or not player:IsValid() then
        player = FindFirstOf("TresUIPlayerController")
        if not player or not player:IsValid() then return false end
    end
    confirm = confirm or { KeyName = FName("Gamepad_FaceButton_Bottom") }
    return player:IsInputKeyDown(confirm)
end

local held, shown, read_at, open_since = true, -1, 0, nil
local function watch()
    if not alive() or not words then return end
    if ours_open then
        local now, friend = confirming(), friends[above + row]
        open_since = open_since or os.clock()
        if now and not held and friend and os.clock() - open_since > SETTLED then guarded(press, friend) end
        held = now
    else
        held, open_since = true, nil
        if last_main == MAIN + PLACE then
            above = 0
            guarded(keep_ours)
        end
    end
    if session and session.changed ~= shown then
        shown = session.changed
        local clip = button(PLACE)
        if clip and title.GMOptions[PLACE] == (ours_open and SPECIAL or NONE) then
            clip:SetMemberValue("label", text((headline())))
        end
        if ours_open then
            fill_submenu()
            submenu_help()
        elseif last_main == MAIN + PLACE then
            help((select(2, headline())))
        end
    end
end

function menu.start(with)
    session = with
    menu.refresh()
    local function data(name, offset, kind)
        RegisterCustomProperty({ Name = name, Type = kind or PropertyTypes.IntProperty, BelongsToClass = CLASS,
            OffsetInternal = offset, ArrayProperty = kind and { Type = PropertyTypes.IntProperty } or nil })
    end
    data("GMCount", 0x6E8)
    data("GMOptions", 0x6F8, PropertyTypes.ArrayProperty)
    data("GMLength", 0x700)
    data("GMRoom", 0x704)

    RegisterHook("/Script/TresGame.TresUIParts:OnAnchorIn", function(self, _, _, index)
        local parts = self:get()
        if parts:GetClass():GetFName():ToString() ~= "TresUIP_Title" then return end
        title = parts
        local value = index:get()
        if guarded(insert) then return end
        guarded(selected, value)
        -- The game writes its own help text after this notice.
        ExecuteInGameThread(function() guarded(remind, value) end)
    end)

    NotifyOnNewObject(CLASS, function(object)
        title, last_main, ours_open = object, 0, false
    end)

    -- Never LoopAsync: it runs the script in a second thread and ends up breaking its memory.
    LoopInGameThreadWithDelay(50, function()
        guarded(insert)
        -- GummiHub may leave the list after the game has opened.
        if #friends == 0 and os.clock() - read_at > 2 then
            read_at = os.clock()
            guarded(menu.refresh)
        end
    end)
    LoopInGameThreadWithDelay(1, function() guarded(watch) end) -- a tap is only a few frames long
end

return menu
