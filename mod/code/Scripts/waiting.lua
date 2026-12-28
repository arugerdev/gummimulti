-- The screen of whoever has to wait for the friend, with the pieces of the pause of the game.
local loader = require("loader")

local MOVIE = "/Game/UI/Scaleform/13_pause/Pause.Pause"
local MENU = "root.gameOverMenu" -- it has a title that can be written, unlike the one of the pause
local TITLE, BUTTONS = MENU .. ".txTitle", MENU .. ".btnSet"
local MIDDLE, HEIGHT = 960, 340
local LETTERS, SIZE, WIDEST = "KH2 ALL MENU ver1.22", 54, 1500
local OFFER = 3 -- seconds until it can be left
local KEYS = { "Enter", "LeftMouseButton", "Gamepad_FaceButton_Bottom" }

local function text(value) return { ASType = 6, ASString = value } end

return function()
    local self = { opened = 0 }
    local movie, ready, asked, tried, since, written, offered, held, keys = nil, false, 0, -1, nil, nil, false, true, nil

    local function open(now)
        if now - tried < 0.5 then return end
        tried = now
        local kind, library = loader.find(MOVIE), loader.find("/Script/ScaleformUI.Default__ScaleformBlueprintLibrary")
        if not kind or not library then return end
        local none = CreateInvalidObject()
        movie = library:OpenMovie(kind, none, none, none, true, false)
        if not movie or not movie:IsValid() then movie = nil return end
        movie:SetMovieCanReceiveInput(false)
        movie:SetMovieCanReceiveFocus(false)
        ready, asked, written, offered, self.opened = false, now, nil, false, self.opened + 1
    end

    -- One moment after opening it: before, it is not there yet.
    local function prepare()
        movie:GotoAndStop("root", "loop")
        movie:SetVisibility("root.pauseMenu", false)
        movie:GotoAndStop("root.stageBg", "loop")
        movie:GotoAndStop(MENU, "loop")
        movie:SetPosition(MENU, MIDDLE, HEIGHT)
        for _, part in ipairs({ ".base", ".hintText" }) do movie:SetVisibility(MENU .. part, false) end
        for i = 1, 5 do movie:SetVisibility(BUTTONS .. ".coBtn" .. i, i == 1) end
        movie:SetPosition(BUTTONS, 0, 261)
        ready = true
    end

    local function write(title, line)
        written = title .. "\n" .. line
        local field = TITLE .. ".textField"
        local safe = title:gsub("[&<>]", { ["&"] = "&amp;", ["<"] = "&lt;", [">"] = "&gt;" })
        local plain = true
        for _, letter in utf8.codes(title, true) do plain = plain and letter < 0x180 end
        local function put(size)
            movie:SetVariableValue(field, "htmlText", text(('<P ALIGN="CENTER"><FONT %sSIZE="%d" COLOR="#D8D8D8">%s</FONT></P>'):format(plain and ('FACE="%s" '):format(LETTERS) or "", size, safe)))
            return movie:GetVariableValue(field, "width").ASNumber
        end
        movie:SetVariableValue(field, "wordWrap", { ASType = 2, ASBoolean = false })
        movie:SetVariableValue(field, "autoSize", text("center"))
        local wide = put(SIZE)
        if wide > WIDEST then wide = put(math.floor(SIZE * WIDEST / wide)) end
        movie:SetPosition(TITLE, -(movie:GetVariableValue(field, "x").ASNumber + wide / 2), 195)
        movie:SetVariableValue(BUTTONS .. ".coBtn1", "label", text(line))
        movie:GotoAndPlay(BUTTONS .. ".coBtn1", "normal")
    end

    -- In each frame of the wait. `leave` is the text of the button to go on alone. Returns true when it is pressed.
    function self:show(now, controller, title, line, leave)
        since = since or now
        if not movie or not movie:IsValid() then
            movie = nil
            open(now)
            return false
        end
        if not ready then
            if now - asked > 0.1 then prepare() end
            return false
        end
        if written ~= title .. "\n" .. line then
            write(title, line)
        end
        if now - since < OFFER then return false end
        if not offered then
            offered, held = true, true
            movie:SetVariableValue(BUTTONS .. ".coBtn2", "label", text(leave))
            movie:SetVisibility(BUTTONS .. ".coBtn2", true)
            movie:GotoAndPlay(BUTTONS .. ".coBtn2", "select")
        end
        if not keys then
            keys = {}
            for i, name in ipairs(KEYS) do keys[i] = { KeyName = FName(name) } end
        end
        local down = false
        if controller and controller:IsValid() then for _, key in ipairs(keys) do down = down or controller:IsInputKeyDown(key) end end
        local pressed = down and not held
        held = down
        return pressed
    end

    function self:hide()
        if movie and movie:IsValid() then movie:Close(true) end
        movie, ready, since, written, offered, held = nil, false, nil, nil, false, true
    end
    function self:shown() return written ~= nil end
    return self
end
