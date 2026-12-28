-- A section of ours in the pause menu, with the pieces of the game.
--
-- The menu has nine buttons and the game never uses all of them: ours takes the first free one. It
-- opens the screen of "Help", which has two lists, a title and a text below. The game moves the
-- selection, plays its sounds and goes from one list to the other. While ours is open, the game is
-- left without pages of its own, so pressing one opens nothing, and the contents are ours.
local whole = require("loader").whole
local MENU, HELP = "TresUIP_CampMenu", "TresUIP_CampMenuGameHelp"
local OPENS_HELP = 7 -- what a button tells to the game when it is pressed
local BUTTONS, ROWS = 9, 10
local TOP, LEFT, RIGHT = 100, 801, 802 -- the selection announces 101..109 in the menu, and the two lists
local ICON = "save3" -- a globe
local SETTLED = 0.2 -- seconds: the press that enters the list is not for a row
local FILL = 0.1 -- seconds between looks at the contents
local FIRST_HELP = 31 -- the first subject that the story gives
local FLAG, NUMBER, TEXT = 2, 3, 6

local function number(value) return { ASType = NUMBER, ASInt = value } end
local function text(value) return { ASType = TEXT, ASString = value } end

-- `contents()` gives the sections: { text, help, mark, rows() }, and each row is { text, help, mark, press(menu) }.
-- `title()` gives the name of the button, its help and whether it has news, and the title of the screen.
-- `news()` gives what has just happened, if anything.
return function(contents, title, news)
    local self = { errors = 0, opened = 0 }
    local menu, screen, place
    local top, side, entered = 0, LEFT, 0
    local sections, section, pages = {}, 1, {}
    local rows, counted, filled = {}, {}, 0
    local focused = false -- whether the selection is already in the lists
    local back_at -- the button to go back to
    local returning = false -- from a page to the one before
    local opened_at = 0
    local refreshing = false -- by us, and not by the game
    local kept -- how many pages of the game's there were

    local function guarded(action, ...)
        local ok, result = pcall(action, ...)
        if ok then return result end
        self.errors, self.why = self.errors + 1, tostring(result)
    end

    -- When the world changes the game throws its menu away a piece at a time: with the first sign of
    -- it everything is let go, because asking a piece that is no more closes the game.
    local buttons
    local function let_go() menu, screen, buttons, self.open = nil, nil, nil, false end
    local function keep(found)
        if menu and menu:GetAddress() ~= found:GetAddress() then let_go() end
        menu = found
    end
    local function alive()
        if menu and not whole(menu) then let_go() end
        return menu ~= nil and menu.m_ObjTopMenu:IsValid()
    end
    local function shown() return alive() and screen ~= nil and whole(screen) and screen.m_CategoryList:IsValid() and screen.m_CategoryList.m_ASObject:IsValid() end
    local function game() return StaticFindObject("/Script/TresGame.Default__TresGameBlueprintLibrary") end
    local function name_of(object) return object:GetMemberValue("name").ASString:ToString() end
    local function state(object) return object:GetMemberValue("currentLabel").ASString:ToString() end

    local function button(at)
        if not buttons or not buttons[1] or not buttons[1]:IsValid() or not buttons[1].m_ASObject:IsValid() then
            buttons = {}
            for _, one in ipairs(FindAllOf("TresASProxyRSLTopMenuCmd") or {}) do
                if whole(one) and one.m_ASObject:IsValid() then
                    local which = tonumber(name_of(one.m_ASObject):match("^topMenu(%d)$"))
                    if which then buttons[which] = one end
                end
            end
        end
        local one = buttons[at]
        return one and one:IsValid() and one.m_ASObject:IsValid() and one or nil
    end

    -- Without a subject yet, at the start of the story, the screen of "Help" does not let anybody in.
    -- It has one while the menu is open.
    local lent, stopped_at = false, nil
    local function lend()
        if not lent and not game():TresUI_IsOpenedGameHelpFlag(FIRST_HELP) then
            lent = true
            game():TresUI_SetGameHelpFlag(FIRST_HELP, true)
        end
    end
    -- What the game does by itself when it opens the menu, and not when it is opened from here.
    local function stop_time(yes)
        local controller = FindFirstOf("PlayerController")
        if controller and controller:IsValid() then StaticFindObject("/Script/Engine.Default__GameplayStatics"):SetGamePaused(controller, yes) end
        stopped_at = yes and os.clock() or nil
    end
    local function after_closing()
        if (lent or stopped_at) and not self:paused() then
            if stopped_at and os.clock() - stopped_at > 1 then stop_time(false) end
            if lent and not stopped_at then
                lent = false
                game():TresUI_SetGameHelpFlag(FIRST_HELP, false)
            end
        end
    end

    -- The game fills and hides its buttons each time that the menu opens, and leaves the others alone.
    local dressed
    local function insert()
        if not alive() or state(menu.m_ObjTopMenu) == "off" then dressed = nil if not self.open then top = 0 end return end
        local name, help, mark = title()
        local function mine(one) return one.m_ASObject:GetMemberValue("label").ASString:ToString() == name end
        local function visible(one) return one.m_ASObject:GetMemberValue("visible").ASBoolean end
        local one = dressed and button(place)
        if not one or not mine(one) then
            dressed, place = nil, nil
            local first = button(1)
            if not first or not visible(first) then return end
            for at = 2, BUTTONS do
                one = button(at)
                if not one then return end
                if mine(one) or not visible(one) then place = at break end
            end
            if not place then return end
            lend()
        end
        if not visible(one) then one.m_ASObject:SetVisible(true) end
        local look = name .. help .. tostring(mark)
        if dressed ~= look then
            one.m_ASObject:SetMemberValue("userParam", number(OPENS_HELP))
            one.m_ASObject:SetMemberValue("label", text(name))
            one.m_CategoryIcon:GotoAndStop(ICON)
            one.m_HelpMessage:SetMemberValue("text", text(help))
            one.m_ASObject:Invoke("setNewMark", { number(mark and 1 or 0) })
            -- It stays selected from the time before.
            if not dressed and top ~= TOP + place then one.m_ASObject:GotoAndPlay("normal") end
            dressed = look
        end
    end

    local function put(list, lines, base)
        local scroll = list.m_ASObject:GetMemberValue("scrollPosition").ASInt
        for i = 1, ROWS do
            local item, line = list.m_ListItems[i], lines[scroll + i]
            local object = item.m_ASObject
            local look = line and line.text .. (line.mark and "!" or "")
            object:SetVisible(line ~= nil)
            if line and (base[i] ~= look or object:GetMemberValue("label").ASString:ToString() ~= line.text) then
                object:SetMemberValue("label", text(line.text))
                object:Invoke("setNewMark", { number(line.mark and 1 or 0) })
                if item.m_DlcMark:IsValid() then item.m_DlcMark:SetVisible(false) end
            end
            base[i] = look
        end
    end

    -- The section where one is stays marked, and the others in the shade.
    local function mark()
        local list = screen.m_CategoryList
        local at = section - list.m_ASObject:GetMemberValue("scrollPosition").ASInt
        local item = at >= 1 and at <= ROWS and list.m_ListItems[at]
        if item and item:IsValid() then item.m_ASObject:GotoAndPlay("decide") end
        list.m_ASObject:Invoke("setHighlight", { { ASType = FLAG, ASBoolean = true } })
    end

    -- How many there are, and the selection inside of them.
    local was = {}
    local function count(list, which, amount, first)
        local object = list.m_ASObject
        if counted[which] ~= amount or first then
            local at, scroll = object:GetMemberValue("focusIndex").ASInt, object:GetMemberValue("scrollPosition").ASInt
            local before = was[which]
            -- When a long list moves, the game counts its own rows and loses the selected one.
            if not first and not counted[which] and before and scroll ~= before.scroll then
                if scroll > before.scroll then at = before.at == 0 and amount - 1 or scroll + ROWS - 1
                else at = before.at == amount - 1 and before.at ~= before.scroll and 0 or scroll end
                object:SetMemberValue("focusIndex", number(at))
            end
            counted[which] = amount
            object:Invoke("setListDataNum", { number(amount) })
            if first or at >= amount then
                object:SetMemberValue("scrollPosition", number(0))
                object:SetMemberValue("focusIndex", number(first and 0 or amount - 1))
                if not first and amount > ROWS then object:SetMemberValue("scrollPosition", number(amount - ROWS)) end
            end
            refreshing = true
            object:Invoke("refreshListData", {})
            refreshing = false
            if which == 1 and side == RIGHT then mark() end
        end
        was[which] = { at = object:GetMemberValue("focusIndex").ASInt, scroll = object:GetMemberValue("scrollPosition").ASInt }
    end

    -- The game writes the title of "Help" only once: it has to be given back.
    local theirs
    local function entitle(name, icon)
        local head = screen.m_StageCategory
        if not head:IsValid() or not head.m_CategoryNameText:IsValid() then return end
        local now, _, _, _, ours = head.m_CategoryNameText:GetMemberValue("text").ASString:ToString(), title()
        if now ~= ours then theirs = { now, state(head.m_CategoryIcon) } end
        head.m_CategoryNameText:SetMemberValue("text", text(name))
        head.m_CategoryIcon:GotoAndStop(icon)
        head.m_BgCategoryIcon:GotoAndStop(icon)
    end

    local seen = { {}, {} }
    local function fill(first)
        if not self.open or not shown() then return end
        -- The game counts its own pages again from time to time, and needs them to select the first row.
        if focused and screen.GMPages ~= 0 then screen.GMPages = 0 end
        sections = contents()
        section = math.max(1, math.min(section, #sections))
        local page = pages[#pages] or sections[section].rows
        rows = page() or {}
        if #rows == 0 and #pages > 0 then
            -- What this page was about is no more.
            table.remove(pages)
            return fill(true)
        end
        count(screen.m_CategoryList, 1, #sections)
        count(screen.m_GameHelpList, 2, #rows, first)
        put(screen.m_CategoryList, sections, seen[1])
        put(screen.m_GameHelpList, rows, seen[2])

        local _, _, _, name = title()
        entitle(name, ICON)
        local at = screen.m_GameHelpList.m_ASObject:GetMemberValue("focusIndex").ASInt + 1
        local line = side == RIGHT and rows[at] or sections[section]
        if screen.m_HelpText:IsValid() and screen.m_HelpText.m_pTxHelpText:IsValid() then
            screen.m_HelpText.m_pTxHelpText:SetMemberValue("text", text(news and news() or line.help or ""))
        end
        filled = os.clock()
    end

    local function open()
        screen = FindFirstOf(HELP)
        if not shown() then return end
        self.open, self.opened, opened_at = true, self.opened + 1, os.clock()
        kept = screen.GMPages
        side, section, pages, counted, seen, focused = LEFT, 1, {}, {}, { {}, {} }, false
        fill(true)
    end
    local function close()
        if not self.open then return end
        self.open = false
        if shown() and kept then
            screen.GMPages = kept
            if theirs then entitle(theirs[1], theirs[2]) end
            for _, list in ipairs({ screen.m_CategoryList, screen.m_GameHelpList }) do
                for i = 1, ROWS do if list.m_ListItems[i].m_DlcMark:IsValid() then list.m_ListItems[i].m_DlcMark:SetVisible(true) end end
            end
        end
    end

    local function focus(index)
        local proxy = menu.m_ASProxyUIComponent
        if proxy:IsValid() and proxy.m_ASObject:IsValid() then proxy.m_ASObject:Invoke("focusAnchor", { number(index) }) end
    end

    -- Another list of rows in the place of this one. Going back returns to the one before.
    function self:push(page) pages[#pages + 1] = page fill(true) end
    function self:pop(all) if all then pages = {} else table.remove(pages) end fill(true) end
    function self:refresh() filled = 0 end

    local function arrived(index)
        if index > TOP and index <= TOP + BUTTONS then
            if self.open and place and index ~= TOP + place then back_at = place end
            top = index
            close()
        elseif self.open and (index == LEFT or index == RIGHT) then
            focused = true
            if index == LEFT and side == RIGHT and #pages > 0 then
                -- Back from a page inside: only one step. The game finishes going to the left first.
                returning = true
                return
            end
            if index ~= side then entered = os.clock() end
            side = index
            fill()
        end
    end

    -- A row that has been pressed says it itself, whatever it was pressed with.
    local function pressed()
        if side ~= RIGHT or os.clock() - entered < SETTLED then return end
        local list = screen.m_GameHelpList
        local at = list.m_ASObject:GetMemberValue("focusIndex").ASInt
        local shown_at = at - list.m_ASObject:GetMemberValue("scrollPosition").ASInt + 1
        local item = shown_at >= 1 and shown_at <= ROWS and list.m_ListItems[shown_at]
        if not item or not item:IsValid() or state(item.m_ASObject) ~= "decide" then return end
        entered = os.clock()
        item.m_ASObject:GotoAndPlay("select")
        local row = rows[at + 1]
        if row and row.press then row.press(self) end
        fill()
    end

    function self:start()
        RegisterCustomProperty({ Name = "GMSide", Type = PropertyTypes.ByteProperty, BelongsToClass = "/Script/TresGame." .. HELP, OffsetInternal = 0x1C9 })
        RegisterCustomProperty({ Name = "GMPages", Type = PropertyTypes.IntProperty, BelongsToClass = "/Script/TresGame." .. HELP, OffsetInternal = 0x1C0 })
        local events = "/Script/TresGame.TresUIParts:"
        local function ours(parts) return parts:GetClass():GetFName():ToString() == MENU end
        RegisterHook(events .. "OnAnchorIn", function(parts, _, _, index)
            local from = parts:get()
            if self.stopped or not ours(from) then return end
            keep(from)
            guarded(arrived, index:get())
        end)
        RegisterHook(events .. "OnListRefreshData", function() end, function(parts)
            local from = parts:get()
            if self.stopped or not ours(from) then return end
            keep(from)
            if not self.open and place and top == TOP + place then guarded(open) end
            -- The game has put its own number of rows.
            if not refreshing then counted, filled = {}, 0 end
        end)
        RegisterHook(events .. "OnListIndexChange", function(parts, _, list, index)
            if self.stopped or not self.open or not ours(parts:get()) then return end
            if name_of(list:get()) == "gameHelpList" and index:get() >= 0 and index:get() + 1 ~= section then
                section, pages = index:get() + 1, {}
                guarded(fill, true)
            end
            filled = 0
        end)
        LoopInGameThreadWithDelay(16, function()
            if self.stopped then guarded(close) return true end
            if not alive() then
                if os.clock() - filled > 1 then
                    filled = os.clock()
                    local found = FindFirstOf(MENU)
                    if found and whole(found) then keep(found) end
                end
                return false
            end
            guarded(insert)
            guarded(after_closing)
            if back_at then
                -- The game goes back to the first button that opens this screen, which is the one of "Help".
                guarded(focus, TOP + back_at)
                back_at = nil
            end
            -- A trip closes the menu without telling.
            if self.open and not self:paused() and os.clock() - opened_at > 1 then guarded(close) end
            if self.open then
                if returning then
                    returning = false
                    table.remove(pages)
                    guarded(function()
                        screen.GMSide = 1 -- for the game, the list on the right
                        focus(RIGHT)
                        fill(true)
                        mark()
                    end)
                end
                guarded(pressed)
                if os.clock() - filled > FILL then guarded(fill) end
            end
            return false
        end)
    end

    -- At the start of the story the game has no pause menu, only a pause without anything in it, and
    -- with a notice on the screen it does not open. Then the same button opens it from here.
    local early, early_at, held, keys = false, 0, false, nil
    function self:replace_pause(yes)
        local library = game()
        local controller = FindFirstOf("TresPlayerControllerSora")
        if not controller or not controller:IsValid() then return end
        if yes ~= early or yes and os.clock() - early_at > 1 then
            early, early_at = yes, os.clock()
            library:TresSetDisableGamePause(controller, yes)
        end
        if not yes then return end
        keys = keys or { { KeyName = FName("M") }, { KeyName = FName("Gamepad_Special_Right") } }
        local down = controller:IsInputKeyDown(keys[1]) or controller:IsInputKeyDown(keys[2])
        if down and not held and not self:paused() and controller.Pawn:IsValid() then
            library:TresUI_OpenCampMenu(controller.Pawn, { Linkage = -1, UUID = 1, ExecutionFunction = FName("None"), CallbackTarget = controller.Pawn })
            stop_time(true)
        end
        held = down
    end
    -- Its frame, with the munny, and whether it is on the screen in any of its parts.
    function self:frame()
        local frame = alive() and menu.m_StageFrame
        return frame and frame:IsValid() and frame.m_ASObject:IsValid() and frame or nil
    end
    function self:paused()
        local frame = self:frame()
        return frame ~= nil and state(frame.m_ASObject) ~= "off"
    end
    function self:stop() self.stopped = true end
    return self
end
