# Persistent preferences

Use `cc.Configuration:getInstance()` on the engine thread. Both engine options and application keys use the same API. A successful write updates the saved preference immediately. Each consumer reads it at the time listed below.

```lua
local cfg = cc.Configuration:getInstance()
print("Show tips", cfg:getValue("showTips", true))
local function saveShowTips(enabled)
    return cfg:setValue("showTips", enabled)
end
```

## Reading and saving

- `getValue(key, fallback)` returns a copy of the stored value, built-in default or optional fallback in that order. Missing values return `nil`. Reading never saves the fallback. A stored `false` or zero takes precedence.
- `setValue(key, value)` saves synchronously and returns a boolean. A failed validation or write leaves the previous preference intact. Save once when a menu change is confirmed. Identical values skip disk writes.
- `setValue(key, nil)` removes the override. Explicitly saving today's default pins that value across future changes to defaults. Omitting the value is a call error.
- Any other UTF-8 string key is application-defined. Names are case sensitive, dots are literal and no registration or prefix is needed. Even `version` and `renderer` are available. Only exact matches in the table below receive special handling.
- Values can be booleans, finite numbers, UTF-8 strings, dense arrays starting at 1 or string-keyed dictionaries, up to 64 nested containers. An empty Lua table is a dictionary. Sparse or mixed tables, cycles and unsupported Lua types can raise conversion errors. Save a changed table explicitly. Use strings for identifiers outside the exact integer range of the Lua VM.

In C++, include [Configuration.h](../cocos/base/Configuration.h) and call `cc::Configuration::getInstance()->setValue(key, cc::Value(...))`. Pass `cc::Value::Null` to delete a key. The getter returns a value copy. Hold the copy for as long as any views into it are in use.

## When built-in preferences take effect

| Key | Default and accepted values | Read point |
| --- | --- | --- |
| `cocos.gfx.desired_api` (internal) | Lowercase backend name, subject to platform rules below | Before device selection. Android creates the device before running game Lua. |
| `cocos.gfx.multithreaded` | `true`, boolean | Device creation and agent setup. Check `graphics.multithreaded` for the active value. |
| `cocos.window.fullscreen_exclusive` | Unset, boolean | Initial desktop fullscreen window only. True requests exclusive, false requests borderless. |
| `cocos.gamepad.windows.wgi` | `false`, boolean | [Windows service](gamepads.md) first maintenance, including while paused. A missing supported WGI device permits XInput fallback. |
| `cocos.fps` | `60`, positive finite FPS with a representable frame interval | Director initialization. Application code can change the interval later. |
| `cocos.display_fps` | `false`, boolean | Director initialization. Use `setStatsDisplay` separately for a live change. |
| `cocos.render.projection` | `"3d"`, also `"2d"` and `"custom"` | Director initialization. The application supplies custom projection logic. |
| `cocos.texture.pixel_format_for_png` | `"rgba8888"`, also `"rgba4444"` and `"rgba5551"` | Director initialization. Default alpha textures fall back to RGBA8 if the device cannot sample the requested format. |
| `cocos.texture.pvrv2_has_alpha_premultiplied` | `false`, boolean | Director initialization, PVR v2 alpha interpretation. |
| `cocos.texture.astc_has_pma` | `true`, boolean | Director initialization, ASTC alpha interpretation. |
| `cocos.texture.etc2_has_pma` | `false`, boolean | Director initialization, ETC2 alpha interpretation. |
| `cocos.3d.animate_quality` | `1` low, `0` skip, `2` high | Each new Animate3D instance. Existing instances retain their quality. |
| `cocos.3d.max_dir_light_in_shader` | `1`, integer 0–4 | Directional light limit, fixed at DeviceGFX creation. |
| `cocos.3d.max_point_light_in_shader` | `1`, integer 0–4 | Point light limit, fixed with the directional limit. |
| `cocos.3d.max_spot_light_in_shader` | `1`, integer 0–4 | Spot light limit, fixed with the other two limits. |

Light limits are shared by shader compilation, uniform layout and all meshes. Recreate the complete device and associated resources or restart the process to use new limits. Reloading a mesh or reattaching a surface keeps the current limits.

The internal graphics backend preference uses the exact lowercase strings `"gles3"`, `"vulkan"` and `"metal"`. Windows, X11 and Android default to Vulkan and accept GLES 3 where available. Native Wayland requires Vulkan. macOS uses Metal. iOS always creates a Metal device and allows only clearing a saved override.

The desktop window is created for the selected API. If device creation fails, startup stops. Switching APIs requires a new window. Android can fall back between Vulkan and GLES 3 at startup and requires a process restart to apply a new preference. Platform overrides and fallback preserve a valid saved preference.

## Storage

Configure [application directories](file-utils.md) before the first read. The engine loads UTF-8 `PersistentData/configuration.json` once per singleton lifetime when the directory is ready. The file contains `version` (1) and `values`. Only explicit preferences appear in `values`. One writer per profile is supported. Each change replaces the file via a temporary file in the same directory. Successful replacement does not guarantee durability during a power loss.

Invalid individual built-in values fall back to defaults. A corrupt, unreadable or newer file blocks writes for that session. Exit, back up the file, then move it aside or use a compatible build before restarting.

Lua callers should check the boolean returned by `setValue`. Read build details through `cc.SystemInfo:getBuild()`. Query `cc.SystemInfo:getGraphics()` for the live API, thread, renderer, device name, limits and features. When the snapshot has `ok = true`, its integer `api` identifies the active backend as `2` for GLES 3, `3` for Metal or `4` for Vulkan. A snapshot has `ok = false` before device publication or after loss or destruction. Check `missing` for unavailable fields and obtain a fresh copy after device changes.
