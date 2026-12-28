-- Handing things over. What is given leaves this game at once and is not forgotten until the other one
-- says how much of it they could keep: the rest comes back. If they leave before that, everything does.
local GIVE, GOT, ASK, NO, LOOK, BAG = 72, 73, 74, 75, 76, 77
local AGAIN = 3 -- seconds until it is sent again
local MUNNY = "" -- its name here
local PIECE = 30 -- things in each message

-- `bag` has what this Sora carries, and `tell(what, name, amount)` says what has happened.
return function(send, bag, tell)
    local self = { changed = 0, asked = {}, theirs = nil, MUNNY = MUNNY }
    local out, seen, coming, last = {}, {}, {}, math.random(1, 1 << 30)
    local arriving

    local function changed() self.changed = self.changed + 1 end
    local function back(one, amount)
        if amount <= 0 then return true end
        if one.name == MUNNY then bag.pay(amount) return true end
        return bag.add(one.name, amount) ~= nil
    end
    local function say_give(id, one) send(string.pack("<BI4I4s1", GIVE, id, one.amount, one.name), true) end

    function self:give(name, amount)
        if name == MUNNY then
            amount = math.min(amount, bag.munny())
            if amount > 0 then bag.pay(-amount) end
        else
            amount = bag.take(name, amount)
        end
        if amount <= 0 then return 0 end
        last = last + 1
        out[last] = { name = name, amount = amount }
        say_give(last, out[last])
        for i, one in ipairs(self.asked) do if one.name == name then table.remove(self.asked, i) break end end
        changed()
        return amount
    end
    function self:ask(name, amount) send(string.pack("<BI4s1", ASK, amount, name), true) tell("asked", name, amount) end
    function self:refuse(i)
        local one = table.remove(self.asked, i)
        if one then send(string.pack("<BI4s1", NO, one.amount, one.name), true) changed() end
    end
    -- What the friend carries, to ask for it. It arrives in `theirs`.
    function self:look() self.theirs = nil send(string.char(LOOK), true) end

    local function show_bag()
        local all = {}
        for _, group in ipairs(bag.groups) do
            for _, name in ipairs(group.things) do
                local many = bag.count(name)
                if many > 0 then all[#all + 1] = string.pack("<s1B", name, math.min(many, 255)) end
            end
        end
        for from = 1, #all + 1, PIECE do
            local to = math.min(from + PIECE - 1, #all)
            send(string.char(BAG, from == 1 and 1 or 0, from + PIECE > #all and 1 or 0) .. table.concat(all, "", from, to), true)
            if from + PIECE > #all then break end
        end
    end

    function self:update(now, together, playing)
        if playing then
            for id, one in pairs(coming) do
                local kept = one.name == MUNNY and one.amount or bag.add(one.name, one.amount)
                if one.name == MUNNY then bag.pay(one.amount) end
                if kept then
                    coming[id], seen[id] = nil, kept
                    send(string.pack("<BI4I4", GOT, id, kept), true)
                    if kept > 0 then tell("got", one.name, kept) end
                    changed()
                end
            end
        end
        for id, one in pairs(out) do
            if one.rest then
                if playing and back(one, one.rest) then
                    if one.rest > 0 then tell("returned", one.name, one.rest) end
                    out[id] = nil
                    changed()
                end
            elseif together then
                one.at = one.at or now
                if now - one.at > AGAIN then
                    one.at = now
                    say_give(id, one)
                end
            end
        end
    end

    function self:take(data)
        local kind = data:byte(1)
        if kind < GIVE or kind > BAG then return false end
        if kind == GIVE then
            local _, id, amount, name = string.unpack("<BI4I4s1", data)
            if seen[id] then
                send(string.pack("<BI4I4", GOT, id, seen[id]), true)
            elseif name == MUNNY or bag.known(name) then
                coming[id] = coming[id] or { name = name, amount = amount }
            else
                seen[id] = 0
                send(string.pack("<BI4I4", GOT, id, 0), true)
            end
        elseif kind == GOT then
            local _, id, kept = string.unpack("<BI4I4", data)
            local one = out[id]
            if one and not one.rest then
                one.rest = math.max(0, one.amount - kept)
                if kept > 0 then tell("given", one.name, math.min(kept, one.amount)) end
            end
        elseif kind == ASK then
            local _, amount, name = string.unpack("<BI4s1", data)
            if name == MUNNY or bag.known(name) then
                for i, one in ipairs(self.asked) do if one.name == name then table.remove(self.asked, i) break end end
                self.asked[#self.asked + 1] = { name = name, amount = amount }
                if #self.asked > 5 then table.remove(self.asked, 1) end
                tell("wanted", name, amount)
            end
        elseif kind == NO then
            local _, amount, name = string.unpack("<BI4s1", data)
            if name == MUNNY or bag.known(name) then tell("refused", name, amount) end
        elseif kind == LOOK then
            show_bag()
        elseif kind == BAG then
            if data:byte(2) == 1 then arriving = {} end
            if arriving then
                local at = 4
                while at <= #data do
                    local name, many
                    name, many, at = string.unpack("<s1B", data, at)
                    if bag.known(name) then arriving[name] = many end
                end
                if data:byte(3) == 1 then self.theirs, arriving = arriving, nil end
            end
        end
        changed()
        return true
    end

    -- They have gone for good: what they did not get to answer comes back.
    function self:alone()
        for _, one in pairs(out) do one.rest = one.rest or one.amount end
        self.asked, self.theirs, coming, seen, arriving = {}, nil, {}, {}, nil
        changed()
    end
    function self:pending() return next(out) ~= nil end
    return self
end
