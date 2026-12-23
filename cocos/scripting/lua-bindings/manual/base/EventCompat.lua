-- Legacy Lua API. Native listeners own their callbacks and clone their configuration.
local function checked(callback)
    if type(callback) ~= 'function' then error('expected a callback function', 3) end
    return callback
end

local function claimed(result)
    if type(result) == 'boolean' then return result end
    -- LuaStack used lua_tointeger, including for numeric strings.
    return math.abs(tonumber(result) or 0) >= 1
end

local keyboard, mouse = cc.EventListenerKeyboard, cc.EventListenerMouse
local single, multi = cc.EventListenerTouchOneByOne, cc.EventListenerTouchAllAtOnce
local function installChannels(class, channels)
    function class:registerScriptHandler(callback, channel)
        local assign = channels[channel]
        if not assign then error('invalid listener channel ' .. tostring(channel), 2) end
        assign(self, checked(callback))
    end
end

-- cc.Handler is installed by the optional framework after Core registration.
installChannels(keyboard, {[38]=keyboard.setKeyPressedCallback, [39]=keyboard.setKeyReleasedCallback})
installChannels(single, {
    [40]=function(self, callback)
        single.setTouchBeganCallback(self, function(touch, event) return claimed(callback(touch, event)) end)
    end,
    [41]=single.setTouchMovedCallback, [42]=single.setTouchEndedCallback, [43]=single.setTouchCancelledCallback,
})
installChannels(multi, {
    [44]=multi.setTouchesBeganCallback, [45]=multi.setTouchesMovedCallback,
    [46]=multi.setTouchesEndedCallback, [47]=multi.setTouchesCancelledCallback,
})
installChannels(mouse, {
    [48]=mouse.setMouseDownCallback, [49]=mouse.setMouseUpCallback,
    [50]=mouse.setMouseMoveCallback, [51]=mouse.setMouseScrollCallback,
})
cc.EventListenerFocus.registerScriptHandler = cc.EventListenerFocus.setFocusChangedCallback

local acceleration = cc.EventListenerAcceleration
function acceleration:create(callback)
    checked(callback)
    return acceleration.createWithCallback(self, function(event)
        local sample = event:getSample()
        callback(event, sample.x, sample.y, sample.z, sample.timestamp)
    end)
end

function acceleration:init(callback)
    if callback ~= nil then checked(callback) end
    acceleration.setAccelerationCallback(self, callback and function(event)
        callback(event:getSample(), event)
    end)
    return true
end

local Node, Scheduler, MenuItem = cc.Node, cc.Scheduler, cc.MenuItem
local lifecycle = Node.LifecycleEvent
local names = {
    [lifecycle.Enter]='enter', [lifecycle.Exit]='exit', [lifecycle.Cleanup]='cleanup',
    [lifecycle.EnterTransitionFinish]='enterTransitionFinish',
    [lifecycle.ExitTransitionStart]='exitTransitionStart',
}
function Node:registerScriptHandler(callback)
    checked(callback)
    Node.setLifecycleCallback(self, function(event) callback(names[event]) end)
end
function Node:unregisterScriptHandler()
    Node.setLifecycleCallback(self, nil)
end
function Node:scheduleUpdateWithPriorityLua(callback, priority)
    Node.scheduleUpdate(self, callback, priority)
end
local unscheduleUpdate = Node.unscheduleUpdate
function Node:unscheduleUpdate(...)
    unscheduleUpdate(self, ...)
end

Scheduler.scheduleScriptFunc = Scheduler.scheduleCallback
function Scheduler:unscheduleScriptEntry(...)
    Scheduler.cancelCallback(self, ...)
end
function MenuItem:registerScriptTapHandler(callback)
    checked(callback)
    MenuItem.setActivationCallback(self, function(item) callback(item:getTag(), item) end)
end
function MenuItem:unregisterScriptTapHandler()
    MenuItem.setActivationCallback(self, nil)
end

-- Layer owns only its own scene-graph listeners. Do not clear other listeners on this node.
local Layer = cc.Layer
local function channel(layer, name)
    local state = layer.__ccLayerInput
    if not state then
        state = {touch={multi=false, swallow=true}, keypad={}, acceleration={}}
        layer.__ccLayerInput = state
    end
    return state[name]
end

local function makeTouchListener(slot)
    local callback = slot.callback
    local listener = slot.multi and multi:create() or single:create()
    if slot.multi then
        local function batch(name)
            return function(touches)
                if #touches == 0 then return end
                local points = {}
                for i, touch in ipairs(touches) do
                    local p, offset = touch:getLocation(), (i-1)*3
                    points[offset+1], points[offset+2], points[offset+3] = p.x, p.y, touch:getId()
                end
                callback(name, points)
            end
        end
        listener:setTouchesBeganCallback(batch('began'))
        listener:setTouchesMovedCallback(batch('moved'))
        listener:setTouchesEndedCallback(batch('ended'))
        listener:setTouchesCancelledCallback(batch('cancelled'))
    else
        local function point(name)
            return function(touch)
                local p = touch:getLocation()
                return claimed(callback(name, p.x, p.y))
            end
        end
        listener:setSwallowTouches(slot.swallow)
        listener:setTouchBeganCallback(point('began'))
        listener:setTouchMovedCallback(point('moved'))
        listener:setTouchEndedCallback(point('ended'))
        listener:setTouchCancelledCallback(point('cancelled'))
    end
    return listener
end

local function makeKeypadListener(slot)
    local callback, listener = slot.callback, keyboard:create()
    listener:setKeyReleasedCallback(function(code)
        if code == 6 then callback('backClicked')
        elseif code == 18 then callback('menuClicked') end
    end)
    return listener
end

-- The platform sensor is shared by all layers. Also release a lease on peer collection.
local activeSensors = 0
local function acquireSensor()
    if activeSensors == 0 then cc.Device:setAccelerometerEnabled(true) end
    activeSensors = activeSensors + 1
    local proxy = newproxy(true)
    local held = true
    local function release()
        if not held then return end
        held = false
        activeSensors = activeSensors - 1
        if activeSensors == 0 then cc.Device:setAccelerometerEnabled(false) end
    end
    getmetatable(proxy).__gc = release
    return proxy, release
end

local function makeAccelerationListener(slot)
    local callback = slot.callback
    return acceleration:createWithCallback(function(event)
        local sample = event:getSample()
        callback(sample.x, sample.y, sample.z, sample.timestamp)
    end)
end

local factories = {touch=makeTouchListener, keypad=makeKeypadListener, acceleration=makeAccelerationListener}
local function refresh(layer, name, slot)
    if slot.listener then
        slot.dispatcher:removeEventListener(slot.listener)
        slot.listener, slot.dispatcher = nil, nil
    end
    if slot.enabled and slot.callback then
        local listener = factories[name](slot)
        local dispatcher = layer:getEventDispatcher()
        dispatcher:addEventListenerWithSceneGraphPriority(listener, layer)
        slot.dispatcher, slot.listener = dispatcher, listener
        if name == 'acceleration' and not slot.sensor then
            slot.sensor, slot.release = acquireSensor()
        end
    elseif slot.release then
        slot.release()
        slot.sensor, slot.release = nil, nil
    end
end

local function enable(layer, name, enabled)
    local slot = channel(layer, name)
    if slot.enabled == enabled then return end
    slot.enabled = enabled
    refresh(layer, name, slot)
end

local function assign(layer, name, callback, enabled)
    if callback ~= nil then checked(callback) end
    local slot = channel(layer, name)
    if enabled ~= nil then slot.enabled = enabled end
    slot.callback = callback
    refresh(layer, name, slot)
end

function Layer:setTouchCallback(callback, multiple, swallow)
    if callback ~= nil then checked(callback) end
    local slot = channel(self, 'touch')
    slot.multi, slot.swallow = multiple == true, swallow == true
    assign(self, 'touch', callback, callback ~= nil)
end
function Layer:setKeypadCallback(callback)
    assign(self, 'keypad', callback, callback ~= nil)
end
function Layer:setAccelerationCallback(callback)
    assign(self, 'acceleration', callback, callback ~= nil)
end

function Layer:registerScriptTouchHandler(callback, multiple, priority, swallow)
    checked(callback)
    if (multiple ~= nil and type(multiple) ~= 'boolean') or
       (priority ~= nil and type(priority) ~= 'number') or
       (swallow ~= nil and type(swallow) ~= 'boolean') then
        error('expected touch callback, optional multi flag, priority and swallow flag', 2)
    end
    local slot = channel(self, 'touch')
    slot.multi, slot.swallow = multiple == true, swallow ~= false
    assign(self, 'touch', callback)
end
function Layer:unregisterScriptTouchHandler() assign(self, 'touch', nil) end
function Layer:setTouchEnabled(enabled) enable(self, 'touch', enabled) end
function Layer:isTouchEnabled() return channel(self, 'touch').enabled == true end
function Layer:setTouchMode(mode)
    if mode ~= 0 and mode ~= 1 then error('expected touch mode 0 or 1', 2) end
    local slot = channel(self, 'touch')
    slot.multi = mode == 0
    refresh(self, 'touch', slot)
end
function Layer:getTouchMode() return channel(self, 'touch').multi and 0 or 1 end
function Layer:setSwallowsTouches(swallow)
    local slot = channel(self, 'touch')
    slot.swallow = swallow
    if slot.listener and not slot.multi then slot.listener:setSwallowTouches(swallow) end
end
function Layer:isSwallowsTouches() return channel(self, 'touch').swallow end

function Layer:registerScriptKeypadHandler(callback) assign(self, 'keypad', checked(callback)) end
function Layer:unregisterScriptKeypadHandler() assign(self, 'keypad', nil) end
function Layer:setKeyboardEnabled(enabled) enable(self, 'keypad', enabled) end
function Layer:isKeyboardEnabled() return channel(self, 'keypad').enabled == true end
function Layer:registerScriptAccelerateHandler(callback) assign(self, 'acceleration', checked(callback)) end
function Layer:unregisterScriptAccelerateHandler() assign(self, 'acceleration', nil) end
function Layer:setAccelerometerEnabled(enabled) enable(self, 'acceleration', enabled) end
function Layer:isAccelerometerEnabled() return channel(self, 'acceleration').enabled == true end
function Layer:setAccelerometerInterval(interval) cc.Device:setAccelerometerInterval(interval) end
