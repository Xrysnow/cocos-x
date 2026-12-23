local Widget = ccui.Widget
local hitTest, detailed = Widget.hitTest, Widget.hitTestDetailed
function Widget:hitTest(...)
    if select('#', ...) ~= 3 then return hitTest(self, ...) end
    local point, camera, out = ...
    if type(out) ~= 'table' then error('ccui.Widget:hitTest expects an output table', 2) end
    local result = detailed(self, point, camera)
    local p = result.localPoint
    -- These overrides historically ignored the output pointer.
    local class = tolua.type(type(self) == 'table' and self['.c_instance'] or self)
    if class == 'ccui.TextField' or class == 'ccui.Slider' then p = nil end
    out.x, out.y, out.z = p and p.x or 0, p and p.y or 0, p and p.z or 0
    return result.hit
end
