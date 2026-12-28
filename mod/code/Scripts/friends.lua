-- The friends of GummiNet. GummiHub leaves them in the folder of the game each time that it opens it:
-- the state in the first line and then, in each one, the handle, the name and the number of
-- their Steam account, if it is known, with tabs between them.
local FILE = "..\\..\\..\\.gummihub\\friends.txt" -- the game runs in its Binaries\Win64

-- Returns the state ("friends", "signedOut", "off", "unreachable" or "missing") and the friends.
return function()
    local file = io.open(FILE, "r")
    if not file then return "missing", {} end
    local friends = {}
    local state = file:read("l") or "missing"
    for line in file:lines() do
        local handle, name, steam = line:match("^([^\t]+)\t([^\t]+)\t?(%d*)$")
        if handle then friends[#friends + 1] = { handle = handle, name = name, steam = math.tointeger(tonumber(steam)) } end
    end
    file:close()
    return state, friends
end
