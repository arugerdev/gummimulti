-- What a character does, turned into small messages, and the way back.
--
-- An animation is named once, in a message that always arrives, and from then on it is a number.
-- The rest goes about 60 times a second in messages that may be lost: each one is complete, so the
-- next one makes up for it.
local PARTS = { "FullBody", "Face", "Mouth" }
local STATE, NAME, PLACE, LOOK, LIFE = 1, 2, 3, 4, 5
local HEAD, PART = "<BI2I4fffI2I2", "<I2BI2BB"

local movement = {}

-- The one who sends.
function movement.writer(parts)
    parts = parts or PARTS
    local writer = { count = 0, ids = {}, last = 0 }

    -- Returns the message, and before it the names that the other does not know yet.
    function writer:write(now, body)
        self.count = (self.count + 1) & 0xFFFF
        local out, names = {}, {}
        out[1] = string.pack(HEAD, STATE, self.count, math.floor(now * 1000) & 0xFFFFFFFF, body.x, body.y, body.z,
            math.floor((body.yaw % 360) / 360 * 65536) & 0xFFFF, math.min(65535, math.floor(body.speed)))
        for _, name in ipairs(parts) do
            local part = body.parts[name]
            local id = 0
            if part then
                id = self.ids[part.clip]
                if not id then
                    id = self.last + 1
                    self.last, self.ids[part.clip] = id, id
                    names[#names + 1] = string.pack("<BI2s2", NAME, id, part.clip)
                end
            end
            out[#out + 1] = part and string.pack(PART, id, part.turn & 0xFF, math.floor(math.max(0, math.min(part.at, 65)) * 1000),
                math.min(255, math.floor((part.rate or 1) * 32 + 0.5)), part.loop and 1 or 0) or string.pack(PART, 0, 0, 0, 0, 0)
        end
        return table.concat(out), names
    end
    -- Where they are, when it changes or to say it `again`. It goes before the first message from there.
    function writer:place(name, again)
        if name == self.where and not again then return nil end
        self.where = name
        return string.pack("<Bs2", PLACE, name)
    end

    -- What is seen of them, only when it changes.
    function writer:look(look)
        local out = { string.pack("<Bs2s2BB", LOOK, look.body, look.anim, (look.scene and 1 or 0) | (look.hidden and 2 or 0) | (look.paused and 4 or 0), #look.hands) }
        out[2] = string.pack("<f", look.floor or -1e9)
        for _, hand in ipairs(look.hands) do out[#out + 1] = string.pack("<s2s1B", hand.kind, hand.socket, hand.shown and 1 or 0) end
        local data = table.concat(out)
        if data == self.seen then return nil end
        self.seen = data
        return data
    end

    -- What is left of their life and all that they can have, only when it changes.
    function writer:life(life, max)
        local data = string.pack("<BI2I2", LIFE, math.max(0, math.min(65535, life)), math.max(1, math.min(65535, max)))
        if data == self.left then return nil end
        self.left = data
        return data
    end

    -- For a new connection: the other does not know any name.
    function writer:reset() self.ids, self.last, self.where, self.seen, self.left = {}, 0, nil, nil, nil end
    return writer
end

local function mix(a, b, t) return a + (b - a) * t end
local function turn(a, b, t) return a + ((b - a + 180) % 360 - 180) * t end

-- The one who receives. It shows the past, a little: what is needed for the next message to have
-- arrived already. That little grows when messages come unevenly and shrinks when they stop.
function movement.reader(parts)
    parts = parts or PARTS
    local reader = { clips = {}, states = {}, newest = nil, offset = nil, uneven = 0, delay = 0.06, lost = 0, late = 0, got = 0 }

    function reader:take(data, now)
        local kind = data:byte(1)
        if kind == NAME then
            local ok, _, id, clip = pcall(string.unpack, "<BI2s2", data)
            if ok then self.clips[id] = clip end
            return
        end
        if kind == PLACE then
            local ok, _, place = pcall(string.unpack, "<Bs2", data)
            -- What they did in the other place is of no use here.
            if ok and place ~= self.where then self.where, self.states = place, {} end
            return
        end
        if kind == LOOK then
            pcall(function()
                local _, body, anim, flags, count, at = string.unpack("<Bs2s2BB", data)
                local look = { body = body, anim = anim, scene = flags & 1 ~= 0, hidden = flags & 2 ~= 0, paused = flags & 4 ~= 0, hands = {} }
                look.floor, at = string.unpack("<f", data, at)
                if look.floor < -1e8 then look.floor = nil end
                for i = 1, math.min(count, 4) do
                    local hand, shown = {}, nil
                    hand.kind, hand.socket, shown, at = string.unpack("<s2s1B", data, at)
                    hand.shown = shown == 1
                    look.hands[i] = hand
                end
                self.look = look
            end)
            return
        end
        if kind == LIFE then
            local ok, _, life, max = pcall(string.unpack, "<BI2I2", data)
            if ok and max > 0 then self.life, self.max = math.min(life, max), max end
            return
        end
        if kind ~= STATE or #data ~= string.packsize(HEAD) + #parts * string.packsize(PART) then return end
        local state, at = { parts = {} }, nil
        local _, count, ms, yaw
        _, count, ms, state.x, state.y, state.z, yaw, state.speed, at = string.unpack(HEAD, data)
        state.yaw, state.t = yaw / 65536 * 360, ms / 1000
        for _, name in ipairs(parts) do
            local id, turns, point, rate, loop
            id, turns, point, rate, loop, at = string.unpack(PART, data, at)
            if id > 0 then state.parts[name] = { id = id, turn = turns, at = point / 1000, rate = rate / 32, loop = loop == 1 } end
        end
        self.got = self.got + 1
        if self.newest then
            local ahead = (count - self.newest) & 0xFFFF
            if ahead == 0 then return end
            if ahead < 0x8000 then
                self.lost, self.newest = self.lost + ahead - 1, count
            else
                self.lost = math.max(0, self.lost - 1)
            end
        else
            self.newest = count
        end

        -- The quickest message says how far apart both clocks are; the others, how uneven the way is.
        local gap = now - state.t
        if not self.offset or gap < self.offset then self.offset = gap else self.offset = self.offset + 0.00002 end
        self.uneven = math.max(gap - self.offset, self.uneven * 0.995)
        local wanted = math.max(0.045, math.min(0.35, 0.03 + self.uneven))
        self.delay = self.delay + (wanted - self.delay) * (wanted > self.delay and 0.2 or 0.01)

        local place = #self.states + 1
        while place > 1 and self.states[place - 1].t > state.t do place = place - 1 end
        table.insert(self.states, place, state)
        if #self.states > 60 then table.remove(self.states, 1) end
    end

    -- What the character is doing now, or nil if nothing has arrived yet.
    function reader:now(now)
        if not self.offset or #self.states == 0 then return nil end
        local t, states = now - self.offset - self.delay, self.states
        self.at = t -- the moment of the other that is on the screen
        while #states > 2 and states[2].t <= t do table.remove(states, 1) end
        local a, b = states[1], states[2]
        local shown = { speed = a.speed, parts = {} }
        if not b or t <= a.t then
            shown.x, shown.y, shown.z, shown.yaw = a.x, a.y, a.z, a.yaw
        else
            local part = (t - a.t) / math.max(0.001, b.t - a.t)
            local far = math.abs(b.x - a.x) + math.abs(b.y - a.y) + math.abs(b.z - a.z) > 600
            if part > 1 then
                -- Nothing new: go on the same way for a moment, and then wait there.
                self.late = self.late + 1
                part = 1 + math.min(t - b.t, 0.12) / math.max(0.001, b.t - a.t)
            end
            if far then part = part >= 1 and 1 or 0 end
            shown.x, shown.y, shown.z = mix(a.x, b.x, part), mix(a.y, b.y, part), mix(a.z, b.z, part)
            shown.yaw = turn(a.yaw, b.yaw, math.min(part, 1))
        end
        local from = b and t >= b.t and b or a
        shown.speed = from.speed
        for name, part in pairs(from.parts) do
            local clip = self.clips[part.id]
            if clip then
                shown.parts[name] = { clip = clip, turn = part.turn, rate = part.rate, loop = part.loop,
                    at = part.at + math.max(0, math.min(t - from.t, 0.2)) * part.rate }
            end
        end
        return shown
    end
    function reader:reset()
        self.clips, self.states, self.newest, self.offset, self.uneven, self.where, self.look, self.life, self.max = {}, {}, nil, nil, 0, nil, nil, nil, nil
    end
    return reader
end

return movement
