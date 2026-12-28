-- Finding a friend: inviting, accepting, leaving and coming back after a cut.
--
-- What happens between two people is said here. The network only knows how to call a friend; what
-- the characters do goes through `link`, once they are together.
local PROTOCOL = 8 -- both need the same one
local HELLO, INVITE, ACCEPT, LEAVE = 16, 17, 18, 19
local RETRY, GIVE_UP = 3, 120 -- seconds, after a cut
local ASK = 0.25 -- seconds between looks at the network

return function(net)
    local self = {
        -- What there is with each friend: "calling", "waiting", "asking", "together", "back", or how it
        -- ended: "absent", "left", "version".
        with = {},
        partner = nil, -- who one is with
        host = false, -- the one who invited keeps the story
        changed = 0, -- grows each time that something here is different
    }
    local network = { phase = "off", peers = {} }
    local asked_at, called_at, lost_at = -1, 0, nil
    local greeted, inbox, invited_at = {}, {}, {}
    local turn = 0 -- grows each time that they are together, also after a cut that was not seen here

    local function set(who, state)
        if self.with[who] ~= state then self.with[who], self.changed = state, self.changed + 1 end
    end
    local function say(who, kind, ...) net.send(who, string.char(kind, ...), true) end
    local function peer(who) return network.peers[who] and network.peers[who].state end
    local function invited(state) return state == "calling" or state == "waiting" end

    local function call(who)
        greeted[who] = nil
        net.call(who)
        network.peers[who] = { state = "calling" }
    end

    local function together(who, host)
        -- With only one friend at a time.
        for other, state in pairs(self.with) do
            if other ~= who and (invited(state) or state == "asking") then
                say(other, LEAVE)
                net.hang_up(other)
                set(other, nil)
            end
        end
        self.partner, self.host, lost_at, inbox = who, host, nil, {}
        turn = turn + 1
        set(who, "together")
    end

    local function again(who)
        lost_at, inbox, turn = nil, {}, turn + 1
        set(who, "together")
    end

    local function apart(who, state)
        if self.partner == who then self.partner, self.host, lost_at, inbox = nil, false, nil, {} end
        greeted[who] = nil
        set(who, state)
    end

    -- Only these can call.
    function self:know(friends)
        net.forget()
        for _, friend in ipairs(friends) do
            if friend.steam then net.know(friend.steam) end
        end
    end

    function self:invite(who)
        if self.partner or invited(self.with[who]) then return end
        for other, state in pairs(self.with) do
            if invited(state) then self:leave(other) end
        end
        if peer(who) == "connected" and greeted[who] then
            say(who, INVITE)
            return set(who, "waiting")
        end
        if peer(who) ~= "connected" then call(who) end
        set(who, "calling")
    end

    function self:accept(who)
        if self.partner or self.with[who] ~= "asking" then return end
        say(who, ACCEPT)
        together(who, false)
    end

    -- Also to take an invitation back or to say no to one.
    function self:leave(who)
        if not self.with[who] then return end
        say(who, LEAVE)
        net.hang_up(who)
        network.peers[who] = nil
        apart(who, nil)
    end

    local function heard(who, data)
        local kind, state = data:byte(1), self.with[who]
        if not kind then return end
        -- From 16 to 31 they are of the session; the rest, of the game.
        if kind < HELLO or kind >= 32 then
            if self.partner == who then inbox[#inbox + 1] = data end
        elseif kind == HELLO then
            if data:byte(2) ~= PROTOCOL then
                net.hang_up(who)
                apart(who, "version")
            end
        elseif state == "version" then
            return
        elseif kind == INVITE then
            if self.partner == who then
                -- They are the one who comes back.
                say(who, ACCEPT)
                again(who)
            elseif invited(state) then
                -- Both invited each other: the lower number is the host, and both know it.
                say(who, ACCEPT)
                together(who, network.me < who)
            else
                set(who, "asking")
            end
        elseif kind == ACCEPT then
            if self.partner == who then
                again(who)
            elseif invited(state) then
                together(who, true)
            end
        elseif kind == LEAVE then
            net.hang_up(who)
            network.peers[who] = nil
            if state == "asking" then apart(who, nil) else apart(who, "left") end
        end
    end

    -- Again from time to time until there is an answer: one can be lost with the line before.
    local function insist(who, now)
        if now - (invited_at[who] or -RETRY) < RETRY then return end
        invited_at[who] = now
        say(who, INVITE)
    end

    function self:update(now)
        if now - asked_at >= ASK then
            asked_at, network = now, net.status()
            self.phase = network.phase
            for who, there in pairs(network.peers) do
                if there.state == "connected" and not greeted[who] then
                    greeted[who] = true
                    say(who, HELLO, PROTOCOL)
                    invited_at[who] = nil
                    if self.with[who] == "calling" then set(who, "waiting") end
                end
                if there.state == "connected" and (self.with[who] == "waiting" or self.partner == who and self.with[who] == "back" and self.host) then
                    insist(who, now)
                end
            end
        end

        for _ = 1, 128 do
            local who, data = net.receive()
            if not who then break end
            -- They called after the last look: without this, their invitation would be taken for a cut.
            if peer(who) ~= "connected" then
                network = net.status()
                asked_at = -1
            end
            heard(who, data)
        end

        for who, state in pairs(self.with) do
            local there = peer(who)
            if there ~= "connected" and there ~= "calling" then
                greeted[who] = nil
                if invited(state) then
                    set(who, "absent")
                elseif state == "asking" then
                    set(who, nil)
                elseif state == "together" then
                    lost_at, called_at = now, now - RETRY
                    set(who, "back")
                end
            end
        end

        -- After a cut the host calls, and the other waits for it.
        local who = self.partner
        if who and self.with[who] == "back" then
            if now - lost_at > GIVE_UP then
                net.hang_up(who)
                apart(who, "absent")
            elseif self.host and now - called_at >= RETRY and peer(who) ~= "calling" and peer(who) ~= "connected" then
                called_at = now
                call(who)
            end
        end
    end

    -- What the characters do, for `companion`.
    self.link = {
        send = function(data, reliable) if self.partner then net.send(self.partner, data, reliable) end end,
        receive = function() return table.remove(inbox, 1) end,
        -- The saved games are the ones of the mod, so the story can be touched.
        safe = function() return not net.kept or net.kept() == "ok" end,
        connected = function() return self.partner ~= nil and self.with[self.partner] == "together" end,
        -- Another number: whatever was said before has to be said again.
        turn = function() return turn end,
    }

    function self:ping()
        local there = self.partner and network.peers[self.partner]
        return there and there.ping
    end
    return self
end
