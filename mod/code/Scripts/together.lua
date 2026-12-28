-- What there is in the section of the pause menu: friends, invitations, trips, settings and exchanges.
local loader = require("loader")
local FEW = { 1, 5, 10, 25, 50 } -- of a thing
local MANY = { 100, 500, 1000, 5000, 10000 } -- of munny
local LASTS = 4 -- seconds that what has just happened stays in the text below
local OLD = 1 -- seconds until what is carried is counted again

-- `parts`: session, friends() -> state and list, name_of(who), guide, rules, trade, bag, words() and forget() to read the friends again.
return function(parts)
    local session, guide, rules, trade, bag = parts.session, parts.guide, parts.rules, parts.trade, parts.bag
    local self = {}
    local news, news_at = nil, -LASTS

    local function words() return parts.words() end
    local function partner() return session.partner and parts.name_of(session.partner) end
    local function linked() return session.link.connected() end
    local function trading() return linked() and rules.on("trade") end
    function self:tell(text) news, news_at = text, os.clock() end

    local function thing(name) return name == trade.MUNNY and words().munny or bag.name(name) end
    local function many(name, amount) return words().many:format(thing(name), amount) end
    local function nothing(text) return { { text = text[1], help = text[2] } } end

    local function invite()
        local w = words()
        local state, list = parts.friends()
        if session.phase == "failed" then return nothing(w.no_network) end
        if session.partner then return nothing({ w.with:format(partner()), w.one_only }) end
        local rows = {}
        for _, friend in ipairs(list) do
            local who = friend.steam
            local what = not who and "unknown" or session.with[who] or "none"
            local text = w.invite[what] or w.invite.none
            rows[#rows + 1] = {
                text = text[1]:format(friend.name), help = "@" .. friend.handle .. ". " .. text[2],
                press = who and what ~= "asking" and function()
                    if what == "calling" or what == "waiting" then session:leave(who) else session:invite(who) end
                end or who and function(menu) menu:push(self.answer(who)) end,
            }
        end
        return #rows > 0 and rows or nothing(w.empty[state] or w.empty.friends)
    end

    -- Joining, or saying no.
    function self.answer(who)
        return function()
            if session.with[who] ~= "asking" then return nil end
            local w, name = words(), parts.name_of(who)
            return {
                { text = w.join_yes, help = w.join_yes_help:format(name), press = function(menu) session:accept(who) menu:pop(true) end },
                { text = w.join_no, help = w.join_no_help:format(name), press = function(menu) session:leave(who) menu:pop(true) end },
            }
        end
    end
    local function join()
        local w, rows = words(), {}
        for who, state in pairs(session.with) do
            if state == "asking" then
                rows[#rows + 1] = { who = who, text = w.asks:format(parts.name_of(who)), help = w.asks_help, mark = true, press = function(menu) menu:push(self.answer(who)) end }
            end
        end
        table.sort(rows, function(a, b) return a.who < b.who end)
        return #rows > 0 and rows or nothing(w.no_invitations)
    end

    local function travel()
        local w = words()
        if not session.partner then return nothing(w.nobody) end
        local can, why = guide:way()
        return { { text = w.travel_to:format(partner()), help = why, press = can and function() guide:go() end or nil } }
    end

    local function settings()
        local w, rows = words(), {}
        local mine = not session.partner or session.host
        for _, name in ipairs(rules.order) do
            local value, rule = rules.get(name), w.rules[name]
            local shown = name == "tough" and w.times:format(tostring(rules.toughness())) or value == 1 and w.yes or w.no
            rows[#rows + 1] = {
                text = w.setting:format(rule[1], shown), help = mine and rule[2] or w.host_decides:format(partner()) .. " " .. rule[2],
                press = mine and function() rules:turn(name) end or nil,
            }
        end
        return rows
    end

    -- How many: only the amounts that there are, and all of it.
    local function amounts(name, giving)
        return function()
            if not trading() then return nil end
            local w, friend = words(), partner()
            local munny = name == trade.MUNNY
            local have = giving and (munny and bag.munny() or not munny and bag.count(name)) or not giving and (munny and math.huge or (trade.theirs or {})[name]) or 0
            if have <= 0 then return nil end
            local rows = {}
            local function row(text, amount)
                rows[#rows + 1] = { text = text, help = (giving and w.give_help or w.ask_help):format(friend, many(name, amount)), press = function(menu)
                    if giving then trade:give(name, amount) else trade:ask(name, amount) end
                    menu:pop()
                end }
            end
            for _, amount in ipairs(munny and MANY or FEW) do
                if amount < have then row((giving and w.give_some or w.ask_some):format(amount), amount) end
            end
            if have < math.huge then row((giving and w.give_all or w.ask_all):format(have), have) end
            return rows
        end
    end

    local function things(group, giving)
        local rows, counted, seen
        return function()
            if not trading() then return nil end
            if rows and os.clock() - counted < OLD and seen == trade.changed then return #rows > 0 and rows or nil end
            local w = words()
            rows, counted, seen = {}, os.clock(), trade.changed
            for _, name in ipairs(group.things) do
                local count = giving and bag.count(name) or not giving and (trade.theirs or {})[name] or 0
                if count > 0 then
                    rows[#rows + 1] = { text = many(name, count), help = giving and w.pick_give or w.pick_ask, press = function(menu) menu:push(amounts(name, giving)) end }
                end
            end
            return #rows > 0 and rows or nil
        end
    end

    local function groups(giving)
        local counted, rows, seen = -OLD, nil, nil
        return function()
            if not trading() then return nil end
            local w = words()
            if not giving and not trade.theirs then return nothing(w.looking) end
            if rows and os.clock() - counted < OLD and seen == trade.changed then return rows end
            rows, counted, seen = {}, os.clock(), trade.changed
            for _, group in ipairs(bag.groups) do
                local kinds = 0
                for _, name in ipairs(group.things) do
                    if (giving and bag.count(name) or not giving and trade.theirs[name] or 0) > 0 then kinds = kinds + 1 end
                end
                if kinds > 0 then
                    rows[#rows + 1] = { text = w.kinds[group.kind], help = giving and w.not_worn or w.pick_ask, press = function(menu) menu:push(things(group, giving)) end }
                end
            end
            if #rows == 0 then rows = nothing(w.no_things) end
            return rows
        end
    end

    -- Something that the friend has asked for.
    local function wanted(one)
        return function()
            local at
            for i, other in ipairs(trade.asked) do if other == one then at = i end end
            if not at or not trading() then return nil end
            local w = words()
            local have = one.name == trade.MUNNY and bag.munny() or one.name ~= trade.MUNNY and bag.count(one.name) or 0
            local amount = math.min(have, one.amount)
            return {
                amount > 0 and { text = w.give_some:format(amount), help = w.give_help:format(partner(), many(one.name, amount)), press = function(menu) trade:give(one.name, amount) menu:pop() end }
                    or { text = w.have_none, help = many(one.name, 0) },
                { text = w.refuse, help = w.refuse_help:format(partner()), press = function(menu) trade:refuse(at) menu:pop() end },
            }
        end
    end

    local function exchange()
        if not session.partner or not rules.on("trade") then return nil end
        local w, rows = words(), {}
        for _, one in ipairs(trade.asked) do
            rows[#rows + 1] = { text = w.wants:format(many(one.name, one.amount)), help = w.wants_help:format(partner()), mark = true, press = function(menu) menu:push(wanted(one)) end }
        end
        local function row(text, page, first)
            rows[#rows + 1] = { text = text[1], help = text[2]:format(partner()), press = function(menu)
                if first then first() end
                menu:push(page)
            end }
        end
        row(w.give_munny, amounts(trade.MUNNY, true))
        row(w.give_things, groups(true))
        row(w.ask_munny, amounts(trade.MUNNY, false))
        row(w.ask_things, groups(false), function() trade:look() end)
        return rows
    end
    local function trades()
        local w = words()
        if not session.partner then return nothing(w.nobody) end
        if not rules.on("trade") then return nothing(w.no_trade) end
        if not linked() then return nothing(w.cut) end
        return { { text = partner(), help = w.trade_with:format(partner()), mark = #trade.asked > 0, press = function(menu) menu:push(exchange) end } }
    end

    local function leave()
        local w = words()
        return { { text = w.leave_yes, help = w.leave_help:format(partner() or ""), press = function(menu)
            if session.partner then session:leave(session.partner) end
            menu:pop(true)
        end } }
    end

    local function asked()
        for _, state in pairs(session.with) do if state == "asking" then return true end end
        return false
    end

    function self.news() return os.clock() - news_at < LASTS and news or nil end
    function self.contents()
        local w = words()
        local all = {
            { text = w.sections.invite[1], help = w.sections.invite[2], rows = invite },
            { text = w.sections.join[1], help = w.sections.join[2], rows = join, mark = asked() },
            { text = w.sections.travel[1], help = w.sections.travel[2], rows = travel },
            { text = w.sections.settings[1], help = session.partner and not session.host and w.host_decides:format(partner()) or w.sections.settings[2], rows = settings },
            { text = w.sections.trade[1], help = w.sections.trade[2], rows = trades, mark = #trade.asked > 0 },
        }
        if session.partner then
            all[#all + 1] = { text = w.sections.leave[1]:format(partner()), help = w.sections.leave[2]:format(partner()), rows = leave }
        end
        return all
    end
    function self.title()
        local w = words()
        return w.title, session.partner and w.with:format(partner()) or asked() and w.title_asked or w.title_help, asked() or #trade.asked > 0, w.heading
    end
    -- What `trade` tells, in a phrase.
    function self:happened(what, name, amount)
        return words().happened[what]:format(partner() or "", many(name, amount))
    end
    return self
end
