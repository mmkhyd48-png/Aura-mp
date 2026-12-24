-- Server-owner-installed companion sandbox. This is NOT an MTA player login.
-- Each authorized web account owns one server-created ped in a reserved dimension.
-- No commands, player elements, player credentials, or anti-cheat decisions are exposed.
local sessions, slots = {}, {}
local limit, lifetime, dimension = 16, 15000, 65001
local originX, originY, floorZ, radius = 1600, -2500, 13.55, 24
local messages, messageId = {}, 0
local speed, minInterval, maxInterval = 4, 80, 250

local function elapsed(now, thenTime)
    return (now - thenTime) % 4294967296
end

local function drop(name)
    local s = sessions[name]
    if not s then return end
    sessions[name], slots[s.slot] = nil, nil
    if isElement(s.ped) then destroyElement(s.ped) end
    if not next(sessions) then messages, messageId = {}, 0 end
end

local function expire()
    local now = getTickCount()
    for name, s in pairs(sessions) do
        if not isElement(s.ped) or elapsed(now, s.last) >= lifetime then drop(name) end
    end
end

setTimer(expire, 1000, 0)
addEventHandler("onResourceStop", resourceRoot, function()
    for name in pairs(sessions) do drop(name) end
end)

local function finite(value, low, high)
    return type(value) == "number" and value == value and value >= low and value <= high
end

local function integer(value, low, high)
    return finite(value, low, high) and value == math.floor(value)
end

local function snapshot(session, data)
    local actors = {}
    for slot = 1, limit do
        local s = slots[slot]
        if s and isElement(s.ped) then
            local x, y, z = getElementPosition(s.ped)
            local _, _, yaw = getElementRotation(s.ped)
            actors[#actors + 1] = {id = slot, x = x, y = y, z = z, yaw = yaw,
                model = getElementModel(s.ped)}
        end
    end
    local chat = {}
    for _, message in ipairs(messages) do
        if message.id > data.cursor and message.id > session.joinedAt then
            chat[#chat + 1] = message
        end
    end
    return {
        headers = {["Content-Type"] = "application/json", ["Cache-Control"] = "no-store"},
        body = toJSON({api = 1, id = data.id, seq = data.seq, port = getServerPort(),
            localId = session.slot, dimension = dimension, actors = actors,
            chat = chat, cursor = messageId, nativePlayers = getPlayerCount()}, true)
    }
end

function route(request)
    if not request.account or isGuestAccount(request.account) then return 403 end
    local name = getAccountName(request.account)
    if not name:match("^aura_[%w_]+$") or
       not hasObjectPermissionTo("user." .. name, "resource.aura_world.play", false) then
        return 403
    end
    if request.method ~= "POST" then return 405 end
    local action = request.path:match("^/v1/(%a+)$")
    if action ~= "open" and action ~= "step" and action ~= "close" then return 404 end
    if #request.body > 1024 then return 413 end
    local data = fromJSON(request.body)
    if type(data) ~= "table" or type(data.id) ~= "string" or
       #data.id ~= 32 or not data.id:match("^%x+$") or
       not integer(data.seq, 0, 2147483647) or
       not integer(data.cursor, 0, 2147483647) then return 400 end
    if data.port ~= getServerPort() then return 409 end
    expire()
    local now = getTickCount()
    local current = sessions[name]

    if action == "open" then
        if data.seq ~= 0 or data.cursor ~= 0 or data.dx ~= nil or data.dy ~= nil or data.chat ~= nil then return 400 end
        if current then return 409 end
        local slot
        for i = 1, limit do if not slots[i] then slot = i; break end end
        if not slot then return 503 end
        local x = originX + (slot - 1) % 4 * 3
        local y = originY + math.floor((slot - 1) / 4) * 3
        local ped = createPed(7, x, y, floorZ, 0)
        if not ped then return 503 end
        -- Server controls position even if a normal MTA client enters streaming range.
        if not setElementDimension(ped, dimension) or not setElementSyncer(ped, false, true) then
            destroyElement(ped); return 503
        end
        if not setElementFrozen(ped, true) then destroyElement(ped); return 503 end
        current = {ped = ped, slot = slot, id = data.id, seq = 0, last = now,
            lastStep = now, lastChat = nil, joinedAt = messageId}
        sessions[name], slots[slot] = current, current
    else
        if not current or current.id ~= data.id or data.seq <= current.seq then return 409 end
        if data.cursor > messageId then return 400 end
        if action == "close" then
            if data.dx ~= nil or data.dy ~= nil or data.chat ~= nil then return 400 end
            drop(name)
            return 204
        end
        if not finite(data.dx, -1, 1) or not finite(data.dy, -1, 1) then return 400 end
        local say = data.chat
        if say ~= nil and (type(say) ~= "string" or #say < 1 or #say > 160 or
           say:find("[%z\1-\31\127]") or not say:find("%S")) then return 400 end
        local delta = elapsed(now, current.lastStep)
        if delta < minInterval then return 429 end
        if say and current.lastChat and elapsed(now, current.lastChat) < 1000 then return 429 end
        local dx, dy = data.dx, data.dy
        local length = math.sqrt(dx * dx + dy * dy)
        if length > 1 then dx, dy = dx / length, dy / length end
        local x, y = getElementPosition(current.ped)
        local distance = speed * math.min(delta, maxInterval) / 1000
        x = math.max(originX - radius, math.min(originX + radius, x + dx * distance))
        y = math.max(originY - radius, math.min(originY + radius, y + dy * distance))
        if length > 0 then
            if not setElementPosition(current.ped, x, y, floorZ) or
               not setElementRotation(current.ped, 0, 0, math.deg(math.atan2(-dx, dy)) % 360) then
                drop(name); return 503
            end
        end
        if say then
            if messageId >= 2147483647 then drop(name); return 503 end
            messageId = messageId + 1
            messages[#messages + 1] = {id = messageId, actor = current.slot, text = say}
            if #messages > 32 then table.remove(messages, 1) end
            current.lastChat = now
        end
        current.seq, current.last, current.lastStep = data.seq, now, now
    end
    return snapshot(current, data)
end
