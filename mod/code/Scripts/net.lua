-- Steam's network, through net.dll. Nil if the library or this UE4SS cannot give it, and why.
return function(folder)
    local net = {}
    for _, name in ipairs({ "check", "open", "mirror", "stop", "know", "forget", "call", "hang_up", "send", "receive", "status", "worse", "keep", "kept" }) do
        net[name] = package.loadlib(folder .. "net.dll", "net_" .. name)
        if not net[name] then return nil, "no library" end
    end
    local check = net.check()
    if check ~= "ok" then return nil, check == "game" and "another version of the game" or "another UE4SS" end

    local send, receive, status = net.send, net.receive, net.status
    function net.send(who, data, reliable) send(who, reliable and 1 or 0, #data, data) end

    -- Who sends it and what, or nothing.
    function net.receive()
        local data = receive()
        if data then return string.unpack("<I8", data), data:sub(9) end
    end

    function net.status()
        local text = status()
        local phase, me = text:match("^(%S+) (%d+)")
        local all = { phase = phase, me = math.tointeger(me), peers = {} }
        for who, state, ping, relayed, place in text:gmatch("\n(%d+) (%S+) (%-?%d+) (%d) (%S+)") do
            all.peers[math.tointeger(who)] = { state = state, ping = tonumber(ping), relayed = relayed == "1", place = place }
        end
        return all
    end
    return net
end
