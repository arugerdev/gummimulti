-- The scenes of the story, seen together: they begin, stop and end at the same time in both games, and are
-- skipped when both want. Whoever is ahead waits, with the game stopped, and says for whom.
local sora, loader = require("sora"), require("loader")
local waiting = require("waiting")

local AT, VOTE, COME = 88, 89, 90
local PAUSED, HELP, AWAY, FELL = 1, 2, 4, 8
local LOOK, IDLE = 0.15, 0.6 -- seconds between looks for the scene, inside and outside of them
local BEAT = 1 -- seconds between messages when nothing changes
local QUIET = 1.5 -- seconds without news that mean that the friend is loading
local FOLLOW = 60 -- seconds in which the friend is expected to come behind, after leaving a place where both were
-- Seconds that one waits: for the friend to begin the scene, to come from somewhere else or from the title, to end it, and to read.
local BEGIN, ARRIVE, FIRST, FINISH, READ, WATCH = 8, 25, 180, 60, 120, 400
local JOIN = 8 -- seconds that there are to get into the scene of the friend, before waiting for its end
local APART, SHOWN = 0.2, 1 -- seconds of difference that are made up for, and that are told
local FADE = 0.3
local OPENING = "cutscene_bt50_bt051" -- the first scene of the game

local BLACK = { R = 0, G = 0, B = 0, A = 1 }

local function game() return loader.find("/Script/TresGame.Default__TresGameBlueprintLibrary") end
local function statics() return loader.find("/Script/Engine.Default__GameplayStatics") end

-- The windows of help, that have to be read before going on. The hooks stay for good.
local function listen()
    if _G.GummiMultiHelp then return end
    _G.GummiMultiHelp = { at = -99 }
    local where = "/Script/TresGame.TresGameBlueprintLibrary:"
    for _, name in ipairs({ "TresUI_OpenGameHelp", "TresUI_OpenGameHelpWithMessage" }) do
        pcall(RegisterHook, where .. name, function() _G.GummiMultiHelp.at = os.clock() end)
    end
end

-- `rules` are the ones of the host and `name()` the one of the friend. `voice` has `words()`, `tell(text)` for a
-- notice and `come()` to go to where the friend is.
return function(send, rules, name, voice)
    local words, tell = voice.words, voice.tell
    local self = { held = 0, skips = 0, synced = 0 }
    local screen = waiting()
    local mine = { flags = 0, key = "", part = "", at = 0 }
    local friend
    local seen, seen_there = {}, {} -- scenes that each one has already been in
    local looked_at, sent_at, last = -1, -9, nil
    local clip -- what moves the scene
    local gate, holding, let_be, skipping = nil, false, {}, nil
    local my_vote, their_vote
    local reading = false
    local place, moved_at, with_at = nil, -99, -99 -- this map, since when, and the last time that both were in one
    local followed = false
    local began = -99 -- since when this scene
    local rose_at = -99 -- last time back from a fall
    listen()

    local function controller()
        local found = FindFirstOf("PlayerController")
        return found and found:IsValid() and found or nil
    end

    -- Which scene there is now, and how far it has got.
    local function look(now)
        if now - looked_at < (mine.key ~= "" and LOOK or IDLE) and not (clip and not (clip:IsValid() and clip.bIsPlaying)) then return end
        looked_at, clip = now, nil
        local key, part = "", ""
        for _, one in ipairs(FindAllOf("MatineeActor") or {}) do
            if one:IsValid() and one.bIsPlaying then
                local scene, piece = one:GetFullName():match("%.(cutscene_[%w_]+):PersistentLevel%.([%w_]+)$")
                if scene then key, part, clip = scene, piece, one break end
            end
        end
        if mine.key ~= key then
            if mine.key ~= "" then seen[mine.key] = now end
            my_vote = nil
        end
        if key ~= mine.key then began = now end
        mine.key, mine.part = key, part
    end

    local window
    local function helping()
        if not window or not window:IsValid() then window = FindFirstOf("TresUIP_GameHelp") end
        if not window or not loader.whole(window) or not window.m_Root:IsValid() then return false end
        local label = window.m_Root:GetMemberValue("currentLabel").ASString:ToString()
        return label == "in" or label == "loop"
    end

    local function theirs(now)
        if not friend or friend.flags & PAUSED ~= 0 or friend.stopped then return friend and friend.at or 0 end
        return friend.at + math.min(now - friend.heard, BEAT * 2)
    end

    local function want(kind, key, now, patience)
        if gate and gate.kind == kind and gate.key == key then return end
        gate = { kind = kind, key = key, since = now, patience = patience }
    end

    -- Why one has to wait now: the kind, or nothing.
    local function reason(now, here)
        if not friend or mine.flags & (AWAY | FELL) ~= 0 or friend.flags & FELL ~= 0 then return nil end
        local key, there = mine.key, friend.key
        local since = friend.flags & AWAY ~= 0 and friend.away or now - friend.heard > QUIET and friend.heard
        local away = since and true or false
        if key ~= "" and there ~= key and not seen_there[key] and (holding or now - began < 3) then
            if away and key == OPENING then return "arrive", key, FIRST end
            if away and now - since < ARRIVE or not away and not here and followed and now - moved_at < FOLLOW then return "arrive", key, ARRIVE end
            if here then return "begin", key, BEGIN end
        end
        if away or not here then return nil end
        if key ~= "" and there == key then
            if friend.flags & PAUSED ~= 0 then return "pause", key .. friend.count, FINISH * 10 end
            if friend.part == mine.part and mine.at - theirs(now) > (holding and 0.03 or APART) then return "apart", key .. mine.part, FINISH * 1.5 end
        end
        -- One of them has already been in it, or cannot get into it, as when coming back from a fall.
        if there ~= "" and there ~= key and not seen_there[there] and (seen[there] or key == "" and (now - rose_at < 30 or now - friend.since > JOIN)) then
            return "finish", there, WATCH
        end
        if key == "" and there == "" and friend.flags & HELP ~= 0 and mine.flags & (HELP | PAUSED) == 0 then return "help", "help" .. friend.count, READ end
        return nil
    end

    -- The screen of the pause of the game, with its button to skip.
    local buttons
    local function skip_button()
        if not buttons or not buttons.m_ASObject:IsValid() then
            buttons = nil
            for _, one in ipairs(FindAllOf("TresUIP_PauseButton") or {}) do
                if loader.whole(one) and one.m_ASObject:IsValid() and one.m_ASObject:GetMemberValue("name").ASString:ToString() == "coBtn2" then buttons = one break end
            end
        end
        return buttons and buttons.m_ASObject
    end
    local dressed, plain, chosen
    local function vote_in_pause(together)
        local button = skip_button()
        if not button then return end
        local param, label = button:GetMemberValue("userParam").ASInt, button:GetMemberValue("label").ASString:ToString()
        if dressed and label ~= dressed then dressed = nil end -- the game has filled it again
        if not together then
            if dressed then
                button:SetMemberValue("userParam", { ASType = 3, ASInt = 1 })
                button:SetMemberValue("label", { ASType = 6, ASString = plain })
                dressed = nil
            end
            return
        end
        if not dressed and param ~= 1 then return end -- this scene cannot be skipped
        plain = dressed and plain or label
        local votes = (my_vote == mine.key and 1 or 0) + (their_vote == mine.key and 1 or 0)
        local now_says = my_vote == mine.key and words().scenes.unvote or ("%s (%d/2)"):format(plain, votes)
        if dressed ~= now_says then
            -- For the game, it is the button to go on.
            button:SetMemberValue("userParam", { ASType = 3, ASInt = 0 })
            button:SetMemberValue("label", { ASType = 6, ASString = now_says })
            dressed = now_says
        end
        local deciding = button:GetMemberValue("currentLabel").ASString:ToString() == "decide"
        if deciding and not chosen then
            my_vote = my_vote ~= mine.key and mine.key or nil
            send(string.char(VOTE) .. (my_vote or ""), true)
            if my_vote and their_vote ~= my_vote then tell(words().scenes.voted:format(name())) end
        end
        chosen = deciding
    end

    local function skip(now, who)
        if skipping then
            if now < skipping.at then return end
            if skipping.script then
                if skipping.script:IsValid() then
                    skipping.script:OnEventSkip()
                    self.skips = self.skips + 1
                end
                skipping.script, skipping.at = nil, now + 0.6
            else
                if who and who.PlayerCameraManager:IsValid() then who.PlayerCameraManager:StartCameraFade(1, 0, FADE, BLACK, false, false) end
                skipping = nil
            end
            return
        end
        if my_vote ~= mine.key or their_vote ~= mine.key or mine.key == "" then return end
        for _, script in ipairs(FindAllOf("TresLevelScriptActor") or {}) do
            if script:IsValid() and script:GetClass():GetFName():ToString() == mine.key .. "_C" then
                if who and who.PlayerCameraManager:IsValid() then who.PlayerCameraManager:StartCameraFade(0, 1, FADE, BLACK, false, true) end
                skipping = { script = script, at = now + FADE + 0.05 }
                break
            end
        end
        my_vote, their_vote = nil, nil
    end

    -- `here` says whether the friend is in this map, `playing` whether there is a character, and `fallen` whether it is down.
    function self:update(now, connected, here, current, playing, fallen)
        if current and current ~= place then
            followed = now - with_at < FOLLOW
            place, moved_at = current, now
        end
        if here and connected then with_at = now end
        local who = controller()
        local stopped = who ~= nil and statics():IsGamePaused(who)
        look(now)
        if clip and clip:IsValid() then mine.at = clip.InterpPosition end
        if reading or now - _G.GummiMultiHelp.at < 1 then reading = helping() end
        local flags = (stopped and not holding and PAUSED or 0) | (reading and HELP or 0) | (playing and 0 or AWAY) | (fallen and FELL or 0)
        local state = flags .. (holding and "h" or "") .. mine.key .. mine.part
        if connected and (state ~= last or now - sent_at > BEAT) then
            last, sent_at = state, now
            send(string.pack("<BBBfs1s1", AT, flags, holding and 1 or 0, mine.at, mine.part, mine.key), true)
        end
        if mine.flags & FELL ~= 0 and flags & FELL == 0 then rose_at = now end
        mine.flags = flags

        local on = connected and (not rules or rules.on("scenes"))
        local together = on and here and friend and mine.key ~= "" and friend.key == mine.key and now - friend.heard < QUIET
        if stopped and mine.key ~= "" then vote_in_pause(together) else chosen = false end
        if together or skipping then if not stopped or holding then skip(now, who) end else their_vote = friend and friend.key ~= mine.key and their_vote or nil end

        local kind, key, patience
        if on and not skipping then kind, key, patience = reason(now, here) end
        if kind and let_be[kind .. key] then kind = nil end
        if kind then
            want(kind, key, now, patience)
            if kind == "arrive" and not gate.called and friend.flags & AWAY == 0 and now - friend.heard < QUIET then
                gate.called = true
                send(string.char(COME), true)
            end
            if now - gate.since > gate.patience then let_be[kind .. key], kind = true, nil end
        end
        if kind and who then
            if not stopped then
                statics():SetGamePaused(who, true)
                self.held = self.held + (holding and 0 or 1)
                holding = true
            end
            -- With its own menu open nobody has to be told to wait.
            local far = kind ~= "apart" or mine.at - theirs(now) > SHOWN
            if holding and far and now - gate.since > 0.25 then
                local w = words().scenes
                if screen:show(now, who, w.waiting:format(name()):upper(), w[kind], w.alone) then let_be[kind .. key] = true end
            end
        else
            gate = nil
            if holding then
                holding = false
                screen:hide()
                if who and stopped then statics():SetGamePaused(who, false) end
            end
        end
        self.gate, self.key, self.at, self.friend = gate and gate.kind, mine.key, mine.at, friend
    end

    function self:take(data, now)
        local kind = data:byte(1)
        if kind == AT then
            local _, flags, stopped, at, part, key = string.unpack("<BBBfs1s1", data)
            local before = friend or { key = "", flags = 0, count = 0, away = now, since = now }
            if before.key ~= "" and before.key ~= key then seen_there[before.key] = now end
            friend = { flags = flags, stopped = stopped == 1, at = at, part = part, key = key, heard = now, since = before.key == key and before.since or now,
                away = flags & AWAY ~= 0 and (before.flags & AWAY ~= 0 and before.away or now) or nil,
                count = before.count + (flags & (PAUSED | HELP) ~= before.flags & (PAUSED | HELP) and 1 or 0) }
        elseif kind == VOTE then
            their_vote = #data > 1 and data:sub(2) or nil
            if their_vote and their_vote == mine.key and my_vote ~= their_vote then tell(words().scenes.asks:format(name())) end
        elseif kind == COME then
            tell(words().scenes.come:format(name()))
            if voice.come then voice.come() end
        else
            return false
        end
        return true
    end
    function self:holding() return holding end

    function self:clear()
        friend, seen_there, my_vote, their_vote, last, let_be = nil, {}, nil, nil, nil, {}
    end
    function self:stop()
        self:clear()
        screen:hide()
        local who = holding and controller()
        if who then statics():SetGamePaused(who, false) end
        holding = false
    end
    return self
end
