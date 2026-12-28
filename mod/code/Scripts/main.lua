-- GummiMulti: entry point of the mod.
local here = debug.getinfo(1, "S").source:gsub("^@", ""):match("^(.*[\\/])")
local RULES = "..\\..\\..\\.gummihub\\gummimulti.txt" -- beside the list of friends
local MENU_FROM = 5 -- the step of the story in Olympus from which the game has its pause menu
local net, why = require("net")(here)
local session = net and require("session")(net)
local mod = { net = net, session = session }

if session then
    net.keep()
    net.open()
    local sora, loader = require("sora"), require("loader")
    local state, friends, names, read_at = "missing", {}, {}, -10
    local function read()
        if os.clock() - read_at > 5 then
            read_at = os.clock()
            state, friends = require("friends")()
            names = {}
            for _, friend in ipairs(friends) do if friend.steam then names[friend.steam] = friend.name end end
        end
        return state, friends
    end
    local function name_of(who)
        if not names[who] then read() end
        return names[who] or "?"
    end
    local bag = require("bag")
    local together, guide
    local rules = require("rules")(RULES)
    local trade = require("trade")(session.link.send, bag, function(what, name, amount)
        guide:tell(together:happened(what, name, amount))
    end)
    mod.rules, mod.trade = rules, trade
    mod.companion = require("companion")(session.link, 0, function() return session.host end, function() return session.partner and name_of(session.partner) or "?" end, rules, trade,
        { words = function() return guide.words() end, tell = function(text) guide:now(text) end,
            -- Nobody is taken out of a fight.
            come = function() if sora.pawn() and not sora.pawn():IsBattleMode() then guide:go() end end })
    guide = require("guide")(session, name_of, function() return mod.companion.story:ready() end, rules)
    mod.guide = guide
    mod.companion.back = function() guide:go() end
    together = require("together")({ session = session, friends = read, name_of = name_of, guide = guide, rules = rules, trade = trade, bag = bag, words = function() return guide.words().menu end })
    mod.menu = require("pause_menu")(together.contents, together.title, together.news)
    mod.menu:start()
    bag.frame = function() return mod.menu:frame() end
    guide.aside = function(text)
        if not mod.menu:paused() and not mod.menu.open then return false end
        together:tell(text)
        return true
    end
    local partner
    local rest = false
    LoopInGameThreadAfterFrames(1, function()
        if mod.stopped then return true end
        local ok, why = pcall(session.update, session, os.clock())
        if not ok then print("[GummiMulti] " .. tostring(why) .. "\n") end
        if session.partner ~= partner then
            partner = session.partner
            rules:alone()
            trade:alone()
        end
        -- The network goes in each frame; what is only for the menus, in one of each two.
        rest = not rest
        if rest then return false end
        local other = mod.companion
        local fine, wrong = pcall(function()
            local look = sora.pawn() and sora.look()
            local playing = look and not look.scene
            local story = playing and loader.find("/Script/TresGame.Default__TresGameBlueprintLibrary"):GetGameFlag(FName("gameflow_HE"))
            mod.menu:replace_pause(playing and (story < MENU_FROM or guide:showing(os.clock()) and not sora.pawn():IsBattleMode()) or false)
            trade:update(os.clock(), session.link.connected(), look and not look.scene)
            mod.guide:update(os.clock(), look and not look.scene, session.partner and other.reader.where, other.state)
        end)
        if not fine and wrong ~= mod.wrong then
            mod.wrong = wrong
            print("[GummiMulti] " .. tostring(wrong) .. "\n")
        end
        return false
    end)
else
    print("[GummiMulti] off: " .. tostring(why) .. "\n")
    if why == "another version of the game" then return mod end
end
function mod.stop()
    mod.stopped = true
    if session and session.partner then session:leave(session.partner) end
    if mod.menu then pcall(mod.menu.replace_pause, mod.menu, false) mod.menu:stop() end
    if mod.companion then mod.companion:stop() end
end
require("title_menu").start(session)
return mod
