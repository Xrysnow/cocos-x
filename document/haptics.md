# Haptic presets and playback

Use `cc::haptics::HapticClip` to import an effect once and play it on a handset or a connected controller. Get the `HapticService` from `cc::Director::getInstance()->getHaptics()` in C++. In Lua, `cc.haptics` provides shortcuts to the Director's service and a shared playback scope. A clip can be shared across targets. Each target represents one connection, so resolve it again after a reconnect. [Clip API](../cocos/haptics/HapticClip.h) · [Playback API](../cocos/haptics/HapticService.h) · [Lua shortcuts](../cocos/scripting/lua-bindings/manual/haptics/Haptics.lua)

## Play a short effect in Lua

This example plays a single tap on a handset. The AHAP event starts at zero seconds and has an explicit intensity and sharpness. To play it on a controller, obtain the target with `h.gamepad(deviceId)` using the device ID from the gamepad frame. Use `h.enumerate()` to list all preset-capable targets. [Gamepad input and feedback](gamepads.md)

```lua
local h = cc.haptics
local tap, diagnostics = h.parse([[
{
  "Version": 1,
  "Pattern": [{"Event": {
    "Time": 0,
    "EventType": "HapticTransient",
    "EventParameters": [
      {"ParameterID": "HapticIntensity", "ParameterValue": 0.7},
      {"ParameterID": "HapticSharpness", "ParameterValue": 0.5}
    ]
  }}]
}
]], {policy = "strict"})
if not tap then return nil, diagnostics end

local target, err = h.handset()
if not target then return nil, err end
return h.play(target, tap, {track = "burst"})
```

On success, `play` returns a playback ID. Pass it to `h.readPlayback(id)` during an update, or to `h.stop(id)` to cancel. On failure, the shortcuts return `nil, err`. Check `err.code`, for example `"unsupported"` when there is no handset target. For scene-owned effects, create a scope with `h.createScope()`, use `scope:play(...)` and `scope:readPlayback(id)`, then call `scope:close()` on scene exit. Always read and stop an ID through the scope that issued it.

## Import a preset

Use `HapticClip::load(path)` or `cc.haptics.load(path)` for a resource on the engine's search path. Use `parse(bytes)` for a complete UTF-8 JSON document already in memory. Both calls are synchronous. A recognized filename extension must agree with the content. Import during resource loading and keep the immutable clip for repeated playback. Reloading an edited file produces a new clip while active playbacks retain their existing timeline. [Resource loading](../cocos/haptics/private/HapticClipFile.cpp)

| Asset | Supported content | Time and authoring details |
| --- | --- | --- |
| Meta Haptics Studio 1.0.x (`.haptic`) | Continuous amplitude envelope, optional frequency envelope and amplitude emphasis. | Times are in seconds. The amplitude envelope requires at least two points spanning a positive duration. |
| Apple AHAP v1 (`.ahap`) | Haptic transients and continuous events, event parameters, dynamic parameters and parameter curves. | Times are in seconds. Compatible import skips audio events and reports them. A pattern needs at least one supported haptic event. |
| RichTap HE v1 (`.he`) | A single `Pattern` with transient or continuous events. | `RelativeTime` and `Duration` are integer milliseconds. A continuous event needs an explicit curve from zero to its duration, with zero intensity at both endpoints. |
| RichTap HE v2 (`.he`) | A `PatternList` with an `AbsoluteTime` for each group. | Each event starts at its group's absolute time plus its own relative time. Each v2 event must specify actuator `Index: 0`. V1 also accepts only index zero when supplied. |

The default `Compatible` policy reports recoverable changes such as clamped values and skipped events. Use `Strict` to reject those losses when validating assets. In C++, a successful `Result<ImportResult>` holds `value->clip` and `value->diagnostics`. In Lua, `h.load(path, {format = "richTapHeV2", policy = "strict"})` returns `clip, diagnostics` on success or `nil, err` on failure. Each diagnostic has a JSON `path`, a `code` and a `message`. On failure, `err.diagnostics` includes the failing field.

Import limits are 1 MiB of JSON, 32 nested containers, 4,096 timeline nodes and 30 seconds of content. `clip:durationMs()` reports the content length before the rendering tail. A single transient at time zero can therefore report zero and still produce a tap. [Meta importer](../cocos/haptics/private/MetaHapticParser.cpp) · [AHAP importer](../cocos/haptics/private/AhapParser.cpp) · [HE importer](../cocos/haptics/private/HeParser.cpp)

## Schedule and mix effects

Keep one `HapticScope` per scene or subsystem when its effects should stop together. Obtain it from `service.createScope()` and retain the successful value. This C++ example takes a scope and a preloaded clip, resolves the player's controller and queues the effect 50 ms ahead.

```cpp
#include "haptics/HapticService.h"

cc::haptics::Result<cc::haptics::PlaybackId> queueImpact(
    cc::haptics::HapticService& service, cc::haptics::HapticScope& scope,
    cc::input::DeviceId device, const cc::haptics::HapticClip& impact)
{
    auto target = service.gamepad(device);
    if (!target.value)
        return {{}, target.error};

    cc::haptics::PlayOptions options;
    options.startAfterMs = 50;
    options.gain = 0.65;
    return scope.play(*target.value, impact, options);
}
```

| Playback option | Behavior |
| --- | --- |
| `track`, `priority` | Each target has eight Normal voices (default priority 64) and three Burst voices (128). When a pool fills, a higher-priority arrival can preempt its lowest-priority voice. Equal or lower priority is dropped. Priorities range from 0 to 255. |
| `gain`, `pan` | Gain ranges from 0 to 1. Pan ranges from −1 (left) to +1 (right) on routes with separate grips. Low/high motors represent texture and mono has a single actuator. |
| `startAfterMs`, `startAt`, `startPolicy` | Schedule up to five seconds ahead. Use a relative delay or share one absolute `startAt` value across calls. In Lua, `local at = assert(h.now():afterMs(50))` obtains an instant 50 ms ahead. Immediate `Auto` starts align with the first writable instant. `FixedTimeline` keeps the requested origin through a cold start. |
| `iterations` | Total plays, including the first. Normal accepts finite repeats within a 30-second rendered span and a 65,536-node total. Burst accepts one iteration with a rendered span up to one second. These bounds include the output tail. |
| `mergeKey` | A nonempty key lets matching requests for the same clip in one scope coalesce. The retired record's `mergedInto` identifies the surviving playback. |
| `requireAmplitude`, `requireNativeScheduled` | Reject a route that cannot vary amplitude or schedule native events, respectively. Query `capabilities(target)` to inspect the current route before choosing these options. |

`readPlayback` reports `Scheduled` or `Active` until the record reaches `Completed`, `Stopped`, `Preempted`, `Dropped`, `Coalesced` or `Failed`. Lua uses lower camel case, for example `"active"`. Inspect `reason` and `error` for interruptions. `logicalStartUs` includes leading silence. `submitted` and `firstSubmitUs` report the first acknowledged nonzero output. Reading a terminal record consumes it. A later read returns `RecordGone`. [Playback records](../cocos/haptics/HapticService.h)

## Control strength and ownership

Use `setOutputSettings` for the user's global preference. For example, `cc.haptics.setOutputSettings({enabled = true, strength = 0.5})` selects half strength. Disabling output or setting strength to zero revokes queued and active body output. Re-enable it before submitting new effects. Use `setCalibration(target, profile)` to replace the version-one preset profile for one connection. It controls continuous and transient gain, actuator balance, texture response, and peak and energy limits. [Settings and calibration](../cocos/haptics/HapticService.h)

`capabilities(target).owner` identifies the current body writer. Preset voices share it. Legacy rumble, audio waveform playback and raw handset effects also use this output. To stop one effect, use its playback ID. Closing a scope cancels that scope's work. Use `scope.stopTarget(target)` when the intent is to stop the target's current writer and previously scheduled work across scopes. Poll the returned ticket with `scope.readOperation(ticket)` for stop confirmation. During handover, availability can be `Stopping`. If the backend cannot confirm a safe stop, it can become `RouteFault`. Focus loss stops output, and a disconnected target must be resolved again. [Service implementation](../cocos/haptics/private/HapticControl.cpp)

## Platform output

| Target | Preset output |
| --- | --- |
| Windows and Linux controllers | The mixer can drive low/high body rumble. A USB DualSense with writable HID and a uniquely paired 48 kHz four-channel audio endpoint can also render separate grip waveforms. On an idle `pcmCandidate`, use `setPcmModeTiming` with measured entry and exit guards for that connection, then optionally `preparePcm` to warm the stream. Both guards are 1–200 ms. Two zeros select ordinary rumble. |
| Android handset and controllers | The vibrator backend selects a public envelope where supported, amplitude steps on devices with amplitude control, or timed on/off pulses. The optional public envelope adapter needs compile SDK 36 or later, Android API 36 or later, and device support. Inspect `envelopeStatus` to distinguish these conditions. Keep the library's `android.permission.VIBRATE` permission in the merged manifest. |
| iOS handset | Core Haptics is available when the hardware advertises haptic support. The backend schedules continuous events and transients. Eligible AHAP clips can use the original pattern. |
| iOS and macOS controllers | GameController haptic localities determine the output. Separate left and right handles allow panning. Controllers that expose only the default locality receive a single mixed signal. |

### Original AHAP and HE playback on handsets

Use the same `play` call for original and mixed playback. The service can submit the clip's retained UTF-8 JSON when the handset has room for the entire pattern and its startup time. This requires a single immediate Normal voice, one iteration, full gain and global strength, centered pan and default calibration. A conflicting effect or gain change can move the remaining content to the mixer using the existing playback ID and timeline. [Route selection](../cocos/haptics/private/HapticControl.cpp)

- On iOS, the original player accepts eligible haptic-only AHAP v1 patterns with non-overlapping continuous events. It checks the duration reported by Core Haptics before starting. [Apple player](../cocos/haptics/private/MobileHaptics-ios.mm)
- On Android, the public envelope route takes precedence. The optional HE player accepts eligible non-overlapping continuous events with 4–16 points per curve, up to 16 events per pattern and up to two groups for v2. Longer curves, overlapping events and transients can still play through the mixer within the general import and playback limits. [HE importer](../cocos/haptics/private/HeParser.cpp)

Android hosts opt into HE for specific firmware and target SDK combinations. The `org.cocos.lib.haptics.heBuilds` application metadata takes semicolon-separated `Build.FINGERPRINT|targetSdkVersion` entries. Set `he_enabled` in the private `cocos_haptics` preferences before the handset route opens (default false). V2 additionally requires a matching `org.cocos.lib.haptics.heV2Builds` entry and `he_v2_enabled` (default true). The backend rechecks preferences, focus and system haptic policy at submission. An app can import both HE formats with the default host settings. [Android adapter](../cocos/platform/android/java/src/org/cocos/lib/CocosHaptics.java)

## Send a raw handset effect

Use `scope.acquireRaw(target)` for exclusive native commands. Check `canReleaseRaw` on the handset first. The default `IfIdle` policy requires a free target. Use `InterruptPreset` when the effect may replace a preset and the route supports a confirmed stop. A lease can be `Pending` during handover. Wait for `raw.state().state` to become `Ready` before sending commands. A ready lease expires after two idle seconds. Keep it while needed and close it to release ownership. In Lua the corresponding calls are `scope:acquireRaw(target, "interruptPreset")`, `raw:state()` and `raw:close()`. [Lease API](../cocos/haptics/HapticService.h)

- On Android, raw handset access requires a verified cancellation bound for the public vibrator. A host can supply a measured `Build.FINGERPRINT|handset|milliseconds` entry in the `cocos_haptic_stop_bounds` string array (1–180 ms). Check `canReleaseRaw` at runtime. A ready lease accepts `oneShot`, `waveform`, `predefined`, `composition` or `envelope` according to the vibrator's capabilities. For example, `raw:oneShot({durationMs = 40, amplitude = 128})` requests a 40 ms pulse. Read the submission ticket through the issuing scope. [Android adapter](../cocos/platform/android/java/src/org/cocos/lib/CocosHaptics.java)
- On Apple, `playPattern` accepts a finite pattern up to five seconds. Event times, durations and curve offsets are in seconds. The result contains a `player` ID and an `operation` ticket. Use the player ID with `sendParameters`, `sendCurve` or `stop`. [Native effect types and bounds](../cocos/haptics/MobileEffects.h)
