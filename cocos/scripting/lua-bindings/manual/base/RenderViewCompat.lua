-- Loaded once during Core registration, including hosts without the Lua framework.
local ios = ...
local View = cc.RenderViewImpl
local desktop = View.createWindowed ~= nil

local function checkCall(method, count, first, last, title)
    if count < first or count > last then
        local expected = first == last and tostring(first) or (first .. ' to ' .. last)
        error('cc.RenderViewImpl:' .. method .. ' expects ' .. expected .. ' arguments, got ' .. count, 3)
    end
    if type(title) ~= 'string' then
        error('cc.RenderViewImpl:' .. method .. ' expects a string title', 3)
    end
end

-- Android and iOS own the surface before the first script runs. Never replace it.
local function hostedView()
    return cc.Director:getInstance():getRenderView()
end

function View:create(...)
    local count = select('#', ...)
    local title, resizable = ...
    checkCall('create', count, 1, desktop and 2 or 1, title)
    if not desktop then return hostedView() end
    if count == 2 and type(resizable) ~= 'boolean' then
        error('cc.RenderViewImpl:create expects a boolean resizable flag', 2)
    end
    return View:createWindowed(title, {width = 960, height = 640}, resizable or false)
end

function View:createWithRect(...)
    local count = select('#', ...)
    local title, rect, zoom, resizable = ...
    checkCall('createWithRect', count, 2, ios and 3 or 4, title)
    if not rect or type(rect.x) ~= 'number' or type(rect.y) ~= 'number'
        or type(rect.width) ~= 'number' or type(rect.height) ~= 'number' then
        error('cc.RenderViewImpl:createWithRect expects a rectangle', 2)
    end
    if count >= 3 and type(zoom) ~= 'number' then
        error('cc.RenderViewImpl:createWithRect expects a numeric zoom', 2)
    end
    if count == 4 and type(resizable) ~= 'boolean' then
        error('cc.RenderViewImpl:createWithRect expects a boolean resizable flag', 2)
    end
    if not desktop then return hostedView() end
    -- Size aliases Vec2, whose converter would read the rectangle's origin first.
    return View:createWindowed(title, {width = rect.width, height = rect.height}, resizable or false, zoom or 1)
end

function View:createWithFullScreen(...)
    local title = ...
    checkCall('createWithFullScreen', select('#', ...), 1, 1, title)
    if not desktop then return hostedView() end
    return View:createFullscreen(title)
end
