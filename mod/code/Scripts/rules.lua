-- What the host decides for both. The guest follows the ones of the host while they are together.
local RULES = 80
local ORDER = { "story", "scenes", "travel", "trade", "names", "tough" }
local FIRST = { story = 1, scenes = 1, travel = 1, trade = 1, names = 1, tough = 1 } -- 1 is yes; `tough` is a step of TOUGH
local TOUGH = { 1, 1.5, 2, 3 } -- how much the enemies last

-- `file` keeps them for the next time.
return function(file)
    local self = { order = ORDER, changed = 0, own = {}, theirs = nil }
    for name, value in pairs(FIRST) do self.own[name] = value end
    local from = file and io.open(file, "r")
    if from then
        for name, value in from:read("a"):gmatch("(%w+)=(%d+)") do
            value = math.tointeger(tonumber(value))
            if FIRST[name] and value <= (name == "tough" and #TOUGH or 1) and (name ~= "tough" or value > 0) then self.own[name] = value end
        end
        from:close()
    end

    function self.get(name) return (self.theirs or self.own)[name] end
    function self.on(name) return self.get(name) == 1 end
    function self.toughness() return TOUGH[self.get("tough")] or 1 end

    function self:message()
        local values = {}
        for i, name in ipairs(ORDER) do values[i] = string.char(self.own[name]) end
        return string.char(RULES) .. table.concat(values)
    end
    -- The next value of one. Only the ones of this game: the guest does not get here.
    function self:turn(name)
        self.own[name] = name == "tough" and self.own[name] % #TOUGH + 1 or 1 - self.own[name]
        self.changed = self.changed + 1
        local to = file and io.open(file, "w")
        if to then
            for _, one in ipairs(ORDER) do to:write(one, "=", self.own[one], "\n") end
            to:close()
        end
    end
    function self:take(data)
        if data:byte(1) ~= RULES then return false end
        local theirs = {}
        for i, name in ipairs(ORDER) do theirs[name] = data:byte(i + 1) or FIRST[name] end
        self.theirs, self.changed = theirs, self.changed + 1
        return true
    end
    function self:alone()
        if self.theirs then self.theirs, self.changed = nil, self.changed + 1 end
    end
    return self
end
