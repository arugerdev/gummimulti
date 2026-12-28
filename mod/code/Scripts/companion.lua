-- Puts together the network, what Sora does and the friend on the screen.
local movement, sora, puppet, loader, label = require("movement"), require("sora"), require("puppet"), require("loader"), require("label")

local BODY = "/Game/Blueprints/EventPawn/ex/p_ex011_0_Event.p_ex011_0_Event_C"
-- Seconds between messages, before trying to show the friend again, and without news until it goes.
local EVERY, AGAIN, SILENCE = 0.0155, 0.5, 3
local ARRIVED = 1.5 -- seconds in a map before making anybody
local GLANCE = 0.1 -- seconds between looks at the clothes

-- `link` takes what this Sora does and brings what the other one does. `aside` moves the friend away:
-- in the mirror, both would be in the same place. `name` gives the one of the friend.
-- `rules` are the ones of the host, `trade` what is handed over, and `voice` has the words and how to tell something.
return function(link, aside, host, name, rules, trade, voice)
    local self = { reader = movement.reader(), sent = 0, bytes = 0, errors = 0, frames = 0, busy = 0, worst = 0, longest = 0 }
    local placed_at = 0
    local looked_at, scene, place, arrived_at = 0, false, nil, 0
    local writer, sent_at, tried_at, heard_at, stopped, before, turn, told = movement.writer(), 0, -AGAIN, 0, false, nil, nil, nil
    aside = aside or 0
    local foes = require("foes")(link.send, host or function() return true end, rules and function() return link.connected() and rules.toughness() or 1 end)
    local shots = require("shots")(link.send, foes)
    local story = require("story")(link.send, rules)
    local rides = require("rides")(link.send)
    local scenes = require("scenes")(link.send, rules, name, voice)
    local loot = require("loot")(link.send, foes)
    local effects = require("effects")(link.send)
    self.scenes, self.loot, self.effects = scenes, loot, effects
    self.rides, self.foes, self.shots, self.story, self.label = rides, foes, shots, story, label.create()

    local function frame(now)
        -- Before reading: what comes now is already of the new connection.
        local connected, current_turn = link.connected(), link.turn and link.turn()
        if self.connected and (not connected or current_turn ~= turn) then
            writer:reset()
            self.reader:reset()
            foes:forget_mine()
            foes:forget_theirs()
            shots:clear()
            rides:clear()
            story:clear()
            scenes:clear()
            loot:again()
            effects:clear()
            told = nil
        end
        self.connected, turn = connected, current_turn
        if rules and connected and host() and told ~= rules.changed then
            told = rules.changed
            link.send(rules:message(), true)
        end
        for _ = 1, 64 do
            local data = link.receive()
            if not data then break end
            heard_at = now
            if not (rules and not host() and rules:take(data)) and not (trade and trade:take(data)) and not foes:take(data, now) and not scenes:take(data, now) and not loot:take(data) and not effects:take(data, now) and not rides:take(data, now) and not shots:take(data, now, self.friend and self.friend:alive() and self.friend:actor()) and not story:take(data, now) then
                local where = self.reader.where
                self.reader:take(data, now)
                if self.reader.where ~= where then foes:forget_theirs() end
            end
        end

        if now - sent_at >= EVERY and self.connected then
            local body = sora.read()
            if body then
                sent_at, self.me = now, body
                local data, names = writer:write(now, body)
                local moved = writer:place(sora.place() or "")
                if moved then
                    link.send(moved, true)
                    foes:forget_mine()
                    shots:clear()
                    loot:clear()
                    loot:again()
                    effects:again()
                end
                if moved or now - placed_at > 2 then
                    if not moved then link.send(writer:place(sora.place() or "", true), true) end
                    placed_at = now
                end
                for _, name in ipairs(names) do link.send(name, true) end
                link.send(data)
                if now - looked_at >= GLANCE then
                    looked_at = now
                    local look = sora.look()
                    if look then
                        look.paused = not look.scene and not scenes:holding() and sora.paused()
                        look.floor = look.paused and sora.floor() or nil
                        scene = look.scene
                        local seen = writer:look(look)
                        if seen then link.send(seen, true) end
                    end
                    local pawn = sora.pawn()
                    local left = pawn and writer:life(pawn:GetHitPoint(), pawn:GetMaxHitPoint())
                    if left then link.send(left, true) end
                end
                self.sent, self.bytes = self.sent + 1, self.bytes + #data
            end
        end

        -- In another world there is nobody to show.
        local current = sora.place()
        if current ~= place then place, arrived_at = current, now end
        local settled = now - arrived_at > ARRIVED
        local here = settled and self.reader.where ~= nil and self.reader.where == current
        shots:update(now, here and self.connected)
        rides:update(now, here and self.connected and now - heard_at < SILENCE, BODY)
        local playing = now - sent_at < 1 and self.me or nil
        -- Falling is shown like a scene too, and nobody has to come and see it.
        local pawn = sora.pawn()
        local fallen = pawn ~= nil and pawn:GetHitPoint() <= 0
        scenes:update(now, self.connected, current ~= nil and self.reader.where == current, current, pawn ~= nil, fallen)
        loot:update(now, self.connected and current ~= nil and self.reader.where == current and now - heard_at < SILENCE, pawn ~= nil)
        effects:update(now, here and self.connected and now - heard_at < SILENCE, pawn, playing, self.friend, scene)
        -- Back from a fight that the friend has already won: next to them, if they are still here.
        if story:fall(now, fallen, pawn ~= nil and not fallen) and here and self.reader:now(now) and self.back then self.back() end
        if not fallen then story:update(now, self.connected, not link.safe or link.safe(), here, scene, playing, self.reader.look and self.reader.look.scene) end
        local state = here and now - heard_at < SILENCE and self.reader:now(now)
        self.scene, self.state = scene, state or nil
        local seen = state and self.me and self.friend and self.friend:alive() and sora.pawn() or nil
        local look = self.reader.look
        self.label:update(now, seen and seen.Controller, seen and self.me, seen and state, name and name() or "?", self.reader.life, self.reader.max,
            rules and not rules.on("names") or scene or look ~= nil and (look.scene or look.hidden))
        if not state then
            if self.friend and (not here or now - heard_at >= SILENCE) then
                self.friend:remove()
                self.friend = nil
            end
            local me = self.connected and here and self.me
            if me then foes:update(now, me, nil) end
            return
        end
        if self.me then foes:update(now, self.me, state) end
        state.y = state.y + aside
        if self.friend and self.friend:alive() then
            local look = self.reader.look
            if look then
                self.friend:hide(scene or look.scene or look.hidden)
                self.friend:dress(look, now)
            end
            return self.friend:show(state, look, now)
        end
        self.friend = nil
        local near = now - tried_at >= AGAIN and sora.pawn()
        if near then
            tried_at = now
            local body = loader.class(BODY, near, now)
            if body then self.friend = puppet.create(near, body, { X = state.x, Y = state.y, Z = state.z }) end
            self.created = (self.created or 0) + (self.friend and 1 or 0)
        end
    end

    -- In each frame: with a time instead, a game at 60 frames would move the friend in one of each two.
    LoopInGameThreadAfterFrames(1, function()
        if stopped then return true end
        local now = os.clock()
        local ok, why = pcall(frame, now)
        if not ok then self.errors, self.why = self.errors + 1, tostring(why) end
        local took = os.clock() - now
        self.frames, self.busy, self.worst = self.frames + 1, self.busy + took, math.max(self.worst, took)
        if before then self.longest = math.max(self.longest, now - before) end
        before = now
        return false
    end)

    function self:stop()
        stopped = true
        foes:stop()
        shots:clear()
        rides:clear()
        scenes:stop()
        effects:clear()
        self.label:remove()
        if self.friend then self.friend:remove() end
        self.friend = nil
    end
    return self
end
