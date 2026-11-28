local h = cc.haptics
local lastService, scope

local function service()
    return cc.Director:getInstance():getHaptics()
end

local function defaultScope()
    local current = service()
    if lastService ~= current or not scope then
        if scope then scope:close() end
        local created, err = current:createScope()
        scope, lastService = created, current
        if not created then return nil, err end
    end
    return scope
end

local function checked(method, receiver, ...)
    local ok, result, err = pcall(method, receiver, ...)
    if not ok then return nil, {code = "invalidArgument", diagnostics = {}} end
    if result == nil then return nil, err end
    return result
end

local function importMethod(name)
    return function(...)
        local result, err = checked(h.HapticClip[name], h.HapticClip, ...)
        if not result then return nil, err end
        return result.clip, result.diagnostics
    end
end

local function serviceMethod(name)
    return function(...)
        local current = service()
        return checked(current[name], current, ...)
    end
end

local function scopeMethod(name)
    return function(...)
        local current, err = defaultScope()
        if not current then return nil, err end
        return checked(current[name], current, ...)
    end
end

local function rawMethod(name)
    return function(raw, ...)
        return checked(h.RawSession[name], raw, ...)
    end
end

---Read a .haptic, .ahap or .he resource synchronously. A recognized extension must match its content.
---Returns the clip and its warnings on success, or nil and the import error.
---@type fun(path: string, options?: cc.haptics.ImportOptions): cc.haptics.HapticClip?, cc.haptics.Diagnostic[]|cc.haptics.ErrorInfo
cc.haptics.load = importMethod("load")

---Compile a complete Meta, AHAP or HE JSON document from UTF-8 bytes (up to 1 MiB, no embedded NUL).
---Returns the clip and its warnings on success, or nil and the import error.
---@type fun(bytes: string, options?: cc.haptics.ImportOptions): cc.haptics.HapticClip?, cc.haptics.Diagnostic[]|cc.haptics.ErrorInfo
cc.haptics.parse = importMethod("parse")

---List the current preset-capable targets and their connection identities.
---@type fun(): cc.haptics.TargetInfo[]
cc.haptics.enumerate = serviceMethod("enumerate")

---Resolve the current handset. Returns Unsupported when the route is unavailable.
---@type fun(): cc.haptics.TargetId?, cc.haptics.ErrorInfo?
cc.haptics.handset = serviceMethod("handset")

---Resolve the body target for a gamepad connection ID from the input frame.
---@type fun(deviceId: integer): cc.haptics.TargetId?, cc.haptics.ErrorInfo?
cc.haptics.gamepad = serviceMethod("gamepad")

---Read live route capabilities and ownership. A disconnected target returns StaleTarget.
---@type fun(target: cc.haptics.TargetId): cc.haptics.Capabilities?, cc.haptics.ErrorInfo?
cc.haptics.capabilities = serviceMethod("capabilities")

---Sample the service's monotonic clock for use with startAt.
---@type fun(): cc.haptics.HapticTime
cc.haptics.now = serviceMethod("now")

---Create an independently cancellable playback scope.
---@type fun(): cc.haptics.HapticScope?, cc.haptics.ErrorInfo?
cc.haptics.createScope = serviceMethod("createScope")

---Replace the connection's version-one calibration profile. Omitted fields use their defaults.
---@type fun(target: cc.haptics.TargetId, profile: cc.haptics.HapticCalibration): boolean?, cc.haptics.ErrorInfo?
cc.haptics.setCalibration = serviceMethod("setCalibration")

---Set global output enablement and strength. Disabling output revokes incompatible writes.
---@type fun(settings: cc.haptics.OutputSettings): boolean?, cc.haptics.ErrorInfo?
cc.haptics.setOutputSettings = serviceMethod("setOutputSettings")

---Apply measured waveform-mode entry and exit guards to an idle USB controller. Two zeros select ordinary rumble.
---@type fun(target: cc.haptics.TargetId, timing: cc.haptics.PcmModeTiming): boolean?, cc.haptics.ErrorInfo?
cc.haptics.setPcmModeTiming = serviceMethod("setPcmModeTiming")

---Prepare a silent USB stream for up to two seconds on an idle target with measured mode timing.
---Poll pcmPreparing and pcmPrepared through capabilities. Playback acquires the HID mode separately.
---@type fun(target: cc.haptics.TargetId): boolean?, cc.haptics.ErrorInfo?
cc.haptics.preparePcm = serviceMethod("preparePcm")

---Submit a preset on the shared playback scope. The playback ID can be polled with readPlayback.
---@type fun(target: cc.haptics.TargetId, clip: cc.haptics.HapticClip, options?: cc.haptics.PlayOptions): cc.haptics.PlaybackId?, cc.haptics.ErrorInfo?
cc.haptics.play = scopeMethod("play")

---Idempotently cancel a playback issued by the shared scope. Poll readPlayback for retirement.
---@type fun(playback: cc.haptics.PlaybackId): boolean?, cc.haptics.ErrorInfo?
cc.haptics.stop = scopeMethod("stop")

---Stop the target's current owner and previously scheduled work. Poll the returned ticket with readOperation.
---@type fun(target: cc.haptics.TargetId): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.stopTarget = scopeMethod("stopTarget")

---Read a playback issued by the shared scope. Reading a terminal result consumes it.
---@type fun(playback: cc.haptics.PlaybackId): cc.haptics.PlaybackSnapshot?, cc.haptics.ErrorInfo?
cc.haptics.readPlayback = scopeMethod("readPlayback")

---Read a ticket issued by the shared scope. Reading a terminal result consumes it.
---@type fun(operation: cc.haptics.OperationId): cc.haptics.OperationSnapshot?, cc.haptics.ErrorInfo?
cc.haptics.readOperation = scopeMethod("readOperation")

---Acquire an exclusive handset lease on the shared scope. The default policy is IfIdle.
---InterruptPreset permits an asynchronous handover. Check the lease state before writing.
---@type fun(target: cc.haptics.TargetId, policy?: cc.haptics.AcquirePolicy): cc.haptics.RawSession?, cc.haptics.ErrorInfo?
cc.haptics.acquireRaw = scopeMethod("acquireRaw")

cc.haptics.android = {}

---Submit one finite Android pulse and return its operation ticket.
---@type fun(raw: cc.haptics.RawSession, pulse: cc.haptics.AndroidOneShot): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.android.oneShot = rawMethod("oneShot")

---Submit a finite sequence of duration and amplitude steps.
---@type fun(raw: cc.haptics.RawSession, waveform: cc.haptics.AndroidWaveform): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.android.waveform = rawMethod("waveform")

---Play a supported predefined effect with a known duration and safe output boundary.
---@type fun(raw: cc.haptics.RawSession, effect: cc.haptics.AndroidEffect): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.android.predefined = rawMethod("predefined")

---Submit an ordered, bounded sequence of Android primitives.
---@type fun(raw: cc.haptics.RawSession, composition: cc.haptics.AndroidComposition): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.android.composition = rawMethod("composition")

---Submit a finite Android envelope with ordered transitions.
---@type fun(raw: cc.haptics.RawSession, envelope: cc.haptics.AndroidEnvelope): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.android.envelope = rawMethod("envelope")

---Cancel the current effect or withdraw a pending acquisition. Read the stop ticket through the owning scope.
---@type fun(raw: cc.haptics.RawSession): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.android.cancel = rawMethod("cancel")

cc.haptics.apple = {}

---Start a finite Core Haptics pattern. Times are in seconds. Set replace to stop the active player first.
---The result identifies the player and its submission ticket.
---@type fun(raw: cc.haptics.RawSession, pattern: cc.haptics.ApplePattern, replace?: boolean): cc.haptics.RawPlayback?, cc.haptics.ErrorInfo?
cc.haptics.apple.playPattern = rawMethod("playPattern")

---Schedule ordered parameter updates within the active player's pattern.
---@type fun(raw: cc.haptics.RawSession, player: cc.haptics.RawPlayerId, parameters: cc.haptics.AppleParameters): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.apple.sendParameters = rawMethod("sendParameters")

---Schedule a curve of up to sixteen ordered control points within the active player's pattern.
---@type fun(raw: cc.haptics.RawSession, player: cc.haptics.RawPlayerId, curve: cc.haptics.AppleParameterCurve): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.apple.sendCurve = rawMethod("sendCurve")

---Stop this lease's player. The ticket completes after native confirmation.
---@type fun(raw: cc.haptics.RawSession, player: cc.haptics.RawPlayerId): cc.haptics.OperationId?, cc.haptics.ErrorInfo?
cc.haptics.apple.stop = rawMethod("stop")
