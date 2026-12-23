local OBB = cc.OBB
local new = OBB.new
function OBB:new(...)
    if select('#', ...) ~= 2 then return new(self, ...) end
    local points, count = ...
    -- A bare pointer cannot prove that count elements are readable.
    if type(points) ~= 'table' or type(count) ~= 'number' or count < 1 or
       count % 1 ~= 0 or count > #points then
        error('cc.OBB:new expects a point array and a positive count within its length', 2)
    end
    if count < #points then
        local prefix = {}
        for i = 1, count do prefix[i] = points[i] end
        points = prefix
    end
    return OBB:fromPoints(points)
end
