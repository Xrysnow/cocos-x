-- Keep legacy output placeholders at the Lua boundary.
local Camera = cc.Camera
local unproject = Camera.unproject
function Camera:unproject(...)
    if select('#', ...) == 3 then
        local viewport, point, result = ...
        if type(result) ~= 'table' or not (tonumber(result.x) and tonumber(result.y) and tonumber(result.z)) then
            error('cc.Camera:unproject expects a Vec3 result placeholder', 2)
        end
        return unproject(self, viewport, point)
    end
    return unproject(self, ...)
end

function cc.OrbitCamera:sphericalRadius(...)
    local radius, zenith, azimuth = ...
    if select('#', ...) ~= 3 or not (tonumber(radius) and tonumber(zenith) and tonumber(azimuth)) then
        error('cc.OrbitCamera:sphericalRadius expects three numeric placeholders', 2)
    end
    local coords = cc.OrbitCamera.getSphericalCoordinates(self)
    -- The orbit action historically measures the radius in units of FLT_EPSILON.
    return coords.radius == 0 and 1 or coords.radius * 8388608, coords.zenith, coords.azimuth
end

local Layer = cc.FastTMXLayer
local getTileGIDAt = Layer.getTileGIDAt
function Layer:getTileGIDAt(...)
    local n = select('#', ...)
    if n ~= 1 and n ~= 2 then
        error('cc.FastTMXLayer:getTileGIDAt expects 1 or 2 arguments', 2)
    end
    local coord, placeholder = ...
    if n == 1 then
        local ok, gid = pcall(getTileGIDAt, self, coord)
        if ok then return gid, 0 end
        return
    end
    if not tonumber(placeholder) then return end
    local ok, info = pcall(Layer.getTileInfoAt, self, coord)
    if not ok then return end
    local flags = info.flags
    if flags >= 0x80000000 then flags = flags - 4294967296 end
    return info.gid, flags
end
