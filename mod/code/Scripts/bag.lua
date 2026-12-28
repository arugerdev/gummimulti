-- What this Sora carries, with the functions of the game.
local sora, loader = require("sora"), require("loader")

local bag = { groups = {} }
local about = {} -- by the name of the thing
for _, group in ipairs(require("catalog")) do
    local things = {}
    for key, text in group[1]:gmatch("(%S+) ([^;%s]+);") do
        things[#things + 1] = key
        about[key] = { space = "kh3_item." .. text:match("^(.*)%."), text = text:match("[^.]+$"), most = group.kind == "keyblade" and 1 or group.most }
    end
    bag.groups[#bag.groups + 1] = { kind = group.kind, things = things }
end

local function game() return loader.find("/Script/TresGame.Default__TresGameBlueprintLibrary") end
local function key_of(name)
    local one = about[name]
    one.key = one.key or FName(name)
    return one.key
end

function bag.known(name) return about[name] ~= nil end
function bag.most(name) return about[name].most end

-- As the game calls it, in its language.
function bag.name(name)
    local one = about[name]
    if not one.shown then
        local out = {}
        local found = loader.find("/Script/Engine.Default__KismetTextLibrary"):FindTextInLocalizationTable(one.space, one.text, out)
        one.shown = found and out.OutText and out.OutText:ToString() or name
    end
    return one.shown
end

-- Without what is being worn.
function bag.count(name)
    local pawn = sora.pawn()
    return pawn and game():BP_TresGetBackyardItemNum(pawn, key_of(name)) or 0
end

-- How many of them could be added or taken away.
function bag.add(name, amount)
    local pawn = sora.pawn()
    if not pawn then return nil end
    local before = bag.count(name)
    -- One of these is enough, and it may be in use.
    if about[name].most == 1 and game():BP_TresHaveItem(pawn, key_of(name)) then return 0 end
    amount = math.min(amount, about[name].most - before)
    if amount <= 0 then return 0 end
    game():BP_TresGetItem(pawn, key_of(name), amount, false)
    return bag.count(name) - before
end
function bag.take(name, amount)
    local pawn = sora.pawn()
    if not pawn then return 0 end
    local before = bag.count(name)
    for _ = 1, math.min(amount, before) do game():BP_TresDropBackyardItemOne(pawn, key_of(name)) end
    return before - bag.count(name)
end

-- The munny is read from the frame of the pause menu, which `bag.frame` gives: only while it is open.
local function munny_text()
    local frame = bag.frame and bag.frame()
    return frame and frame.m_MunnyText:IsValid() and frame.m_MunnyText or nil
end
function bag.munny()
    local shown = munny_text()
    return shown and math.tointeger(tonumber((shown:GetMemberValue("text").ASString:ToString():gsub("%D", "")))) or 0
end
function bag.pay(amount)
    game():BP_AddMunny(amount)
    local shown = amount < 0 and munny_text()
    if shown then shown:SetMemberValue("text", { ASType = 6, ASString = tostring(bag.munny() + amount) }) end
end
return bag
