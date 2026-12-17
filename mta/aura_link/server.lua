-- A companion connection belongs to an authenticated MTA web account.
-- It never creates a player or grants access to player events.
local sessions = {}
local count = 0
local limit = 64
local lifetime = 15000

addEvent("onAuraLinkConnect", false)
addEvent("onAuraLinkDisconnect", false)

local function drop(name, reason)
    sessions[name] = nil
    count = count - 1
    triggerEvent("onAuraLinkDisconnect", resourceRoot, name, reason)
end

local function expire()
    local now = getTickCount()
    for name, session in pairs(sessions) do
        if (now - session.last) % 4294967296 >= lifetime then
            drop(name, "timeout")
        end
    end
end

setTimer(expire, 1000, 0)
addEventHandler("onResourceStop", resourceRoot, function()
    for name in pairs(sessions) do drop(name, "stop") end
end)

function route(request)
    if not request.account or isGuestAccount(request.account) then return 403 end
    local name = getAccountName(request.account)
    if not name:match("^aura_[%w_]+$") or
       not hasObjectPermissionTo("user." .. name, "resource.aura_link.connect", false) then
        return 403
    end
    if request.method ~= "POST" then return 405 end
    local action = request.path:match("^/v1/(%a+)$")
    if action ~= "open" and action ~= "pulse" and action ~= "close" then return 404 end
    if #request.body > 256 then return 413 end
    local data = fromJSON(request.body)
    if type(data) ~= "table" or type(data.id) ~= "string" or
       #data.id ~= 32 or not data.id:match("^%x+$") or
       type(data.seq) ~= "number" or data.seq < 0 or data.seq > 2147483647 or
       data.seq ~= math.floor(data.seq) then return 400 end
    if data.port ~= getServerPort() then return 409 end

    expire()
    local current = sessions[name]
    if action == "open" then
        if data.seq ~= 0 then return 400 end
        if current then return 409 end
        if count >= limit then return 503 end
        sessions[name] = {id = data.id, seq = 0, last = getTickCount()}
        count = count + 1
        triggerEvent("onAuraLinkConnect", resourceRoot, name)
    else
        if not current or current.id ~= data.id or data.seq <= current.seq then return 409 end
        if action == "close" then
            drop(name, "close")
            return 204
        end
        current.seq = data.seq
        current.last = getTickCount()
    end

    local hour, minute = getTime()
    return {
        headers = {["Content-Type"] = "application/json", ["Cache-Control"] = "no-store"},
        body = toJSON({
            id = data.id, seq = data.seq, port = getServerPort(),
            name = getServerName(), version = getVersion().sortable,
            players = getPlayerCount(), capacity = getMaxPlayers(), links = count,
            map = getMapName() or "None", mode = getGameType() or "None",
            hour = hour, minute = minute, weather = getWeather()
        }, true)
    }
end
