-- The name and the life over the friend, with the bar and the letters of the game.
--
-- The game draws its interface with movies. This opens another copy of the one that has the life of
-- the enemies, with everything else in it hidden, and moves it over the head of the friend.
local loader = require("loader")

local MOVIE = "/Game/UI/Scaleform/01_hud/hud_right/HudRight.HudRight"
local WIDTH, HEIGHT = 1920, 1080 -- of the movie
local HEAD = 185 -- from the feet up to over the hair
local NEAR, FAR = 1500, 3500 -- all of it is seen up to here, and nothing from there on
local BIG, SMALL = 1, 0.6 -- size beside them and at the end
local FADE = 4 -- how much of the way it goes in a second, times
local LOW = 0.25 -- part of the life from which it calls for attention
local FRAMES = 500 -- of the bar, from empty to full
local LONGEST = 20 -- letters

local ROOT = "root.hudRight"
local BAR = ROOT .. ".enmHpPack.enmHpSetAll.enmHpSet"
local WINDOW = ROOT .. ".levelUp" -- the one of a new level, for its three texts
local NAME = WINDOW .. ".levelUpSet"
local MIDDLE, OVER = 330, 33 -- where the middle of the bar is inside the movie, to the left and down
local WIDE, HIGH = 0.42, 0.9 -- of the size that the bar has for the enemies
-- The letters of the menus. They are only the ones of the European languages: the others stay in the usual ones of the game.
-- Their box is low, so they grow with it.
local LETTERS, SIZE, GROWN = "KH2 ALL MENU ver1.22", 14, 1.8
local BOX, WIDEST, ABOVE = 285, 270, 57 -- what fits in the box, a long name on the screen, and from the box to the bar
-- The last text goes over the other two, which are its outline: without it, it is not read over the sky.
local TEXTS = { { 1, 0, 0 }, { 2, 2, 2 }, { 3, -2, -1 } }

local WHITE, WARNING, BLACK = "FFFFFF", "FFB030", "000000"

local label = {}

-- How much it is seen and its size, for a distance.
function label.seen(distance)
    local part = math.max(0, math.min(1, (distance - NEAR) / (FAR - NEAR)))
    local close = math.max(0, math.min(1, distance / FAR))
    return 1 - part * part * (3 - 2 * part), BIG + (SMALL - BIG) * close
end

-- From the pixels of the window to the points of the movie, which keeps its shape and leaves the rest at the sides.
function label.point(x, y, width, height)
    local scale = math.min(width / WIDTH, height / HEIGHT)
    return (x - (width - WIDTH * scale) / 2) / scale, (y - (height - HEIGHT * scale) / 2) / scale
end

function label.short(name)
    local stop = utf8.len(name) and utf8.offset(name, LONGEST + 1)
    return stop and stop <= #name and name:sub(1, utf8.offset(name, LONGEST) - 1) .. "..." or name
end

function label.create()
    local self = { alpha = 0, opened = 0 }
    local movie, clip, name, frame, behind, colour, asked
    local before, tried = nil, 0

    local function open(now)
        if now - tried < 0.5 then return false end
        tried = now
        local kind, library = loader.find(MOVIE), loader.find("/Script/ScaleformUI.Default__ScaleformBlueprintLibrary")
        if not kind or not library then return false end
        local none = CreateInvalidObject()
        -- Seen also with the interface of the engine off: the one of the game is always like that.
        movie = library:OpenMovie(kind, none, none, none, true, false)
        if not movie or not movie:IsValid() then movie = nil return false end
        self.opened = self.opened + 1
        movie:SetMovieCanReceiveInput(false)
        movie:SetMovieCanReceiveFocus(false)
        movie:GotoAndStop("root", "loop")
        movie:GotoAndStop(ROOT .. ".enmHpPack", "loop")
        movie:GotoAndStop(ROOT .. ".enmHpPack.enmHpSetAll", "loop")
        movie:GotoAndStop(WINDOW, "loop")
        movie:GotoAndStop(NAME, "set3")
        movie:SetVisibility(ROOT, false)
        clip, name, frame, behind, colour, asked = nil, nil, nil, nil, nil, now
        return true
    end

    -- What the movie brings and is not for this. One moment after opening it: before, it is not there yet.
    local function prepare()
        for i = 1, 20 do movie:SetVisibility(BAR .. ".enmHpS" .. i, false) end
        movie:SetVisibility(BAR .. ".enmHpAddS", false)
        movie:SetVisibility(BAR .. ".enmHpDummy", false)
        movie:GotoAndStopI(BAR .. ".enmHp.enmHpDodai", FRAMES + 1)
        movie:SetVisibility(BAR .. ".enmHp.enmHpDodai.coEnmHpTxt", false)
        for _, part in ipairs({ "rect1", "rect3" }) do movie:SetVisibility(WINDOW .. "." .. part, false) end
        for _, part in ipairs({ "lvupBonusWin1", "lvupBonusWin3", "charaImage", "levelUpTitle", "levelUpStatus" }) do movie:SetVisibility(NAME .. "." .. part, false) end
        movie:SetScale(ROOT .. ".enmHpPack", WIDE * 100, HIGH * 100)
        movie:SetPosition(ROOT .. ".enmHpPack", MIDDLE * WIDE, -OVER * HIGH)
        movie:SetPosition(WINDOW, 0, 0)
        movie:SetPosition(NAME, 0, 0)
        clip = movie:GetMovieClip(ROOT)
        return clip and clip:IsValid()
    end

    local function write(value, tone)
        name, colour = value, tone
        local safe = label.short(value):gsub("[&<>]", { ["&"] = "&amp;", ["<"] = "&lt;", [">"] = "&gt;" })
        local plain = true
        for _, letter in utf8.codes(value, true) do plain = plain and letter < 0x180 end
        local face = plain and ('FACE="%s" '):format(LETTERS) or ""
        local function put(size)
            for _, one in ipairs(TEXTS) do
                movie:SetVariableValue(NAME .. ".txLevelUpCapacity" .. one[1] .. ".textField", "htmlText",
                    { ASType = 6, ASString = ('<P ALIGN="LEFT"><FONT %sSIZE="%d" COLOR="#%s">%s</FONT></P>'):format(face, size, one[1] == 1 and tone or BLACK, safe) })
            end
            return math.max(1, movie:GetVariableValue(NAME .. ".txLevelUpCapacity1.textField", "textWidth").ASNumber)
        end
        local size, wide = SIZE, put(SIZE)
        while wide > BOX and size > 8 do
            size = math.max(8, math.min(size - 1, math.floor(size * BOX / wide)))
            wide = put(size)
        end
        -- The text begins at the left of its box: half of it goes to each side.
        local grown = math.min(GROWN, WIDEST / wide)
        local half = wide * grown / 2 + 2 * grown
        for _, one in ipairs(TEXTS) do
            local box = NAME .. ".txLevelUpCapacity" .. one[1]
            movie:SetScale(box, grown * 100, grown * 100)
            movie:SetPosition(box, one[2] - half, one[3] - size * grown - ABOVE)
        end
    end

    -- `state` is the friend on the screen, `life` what they have left and `max` all of it.
    function self:update(now, controller, me, state, who, life, max, hidden)
        local passed = math.min(0.1, now - (before or now))
        before = now
        local wanted, size, x, y = 0, SMALL, nil, nil
        if state and me and life and not hidden and controller and controller:IsValid() then
            local far = math.sqrt((state.x - me.x) ^ 2 + (state.y - me.y) ^ 2 + (state.z - me.z) ^ 2)
            local spot, wide, high = {}, {}, {}
            wanted, size = label.seen(far)
            if wanted > 0 and controller:ProjectWorldLocationToScreen({ X = state.x, Y = state.y, Z = state.z + HEAD }, spot, false) then
                controller:GetViewportSize(wide, high)
                x, y = label.point(spot.X, spot.Y, wide.SizeX, high.SizeY)
            end
        end
        -- Behind the camera there is no place for it.
        if not x then
            self.alpha = hidden and 0 or math.max(0, self.alpha - passed * FADE)
            if movie and movie:IsValid() and self.shown then movie:SetVisibility(ROOT, false) end
            self.shown = false
            return
        end
        if not movie or not movie:IsValid() then
            open(now)
            return
        end
        if not clip then
            if now - asked > 0.1 then prepare() end
            return
        end
        if not clip:IsValid() then movie = nil return end
        local step = passed * FADE
        self.alpha = self.alpha + math.max(-step, math.min(step, wanted - self.alpha))

        local rate = max > 0 and math.max(0, math.min(1, life / max)) or 0
        -- Somebody with one point left has something in the bar.
        local place = 1 + (life > 0 and math.max(8, math.floor(rate * FRAMES + 0.5)) or 0)
        if place ~= frame then
            frame = place
            movie:GotoAndStopI(BAR .. ".enmHp.enmHpGg", place)
        end
        -- What has just been lost stays in red for a moment, like in the bar of the game.
        local lost = math.max(place, (behind or place) - passed * FRAMES * 0.5)
        if math.floor(lost) ~= math.floor(behind or -1) then movie:GotoAndStopI(BAR .. ".enmHp.enmHpGgR", math.floor(lost)) end
        behind = lost
        local tone = rate <= LOW and WARNING or WHITE
        if tone ~= colour or who ~= name then write(who, tone) end
        local alpha = self.alpha
        if rate <= LOW then alpha = alpha * (0.8 + 0.2 * math.cos(now * 6)) end
        -- The movie counts sizes and opacity from 0 to 100.
        clip:SetDisplayInfo({ Position = { X = x, Y = y, Z = 0 }, Scale = { X = size * 100, Y = size * 100, Z = 100 }, Rotation = 0, XRotation = 0, YRotation = 0,
            Alpha = alpha * 100, Visible = true })
        self.shown, self.x, self.y, self.size = true, x, y, size
    end

    function self:remove()
        if movie and movie:IsValid() then movie:Close(true) end
        movie, clip, self.shown, self.alpha = nil, nil, false, 0
    end
    return self
end

return label
