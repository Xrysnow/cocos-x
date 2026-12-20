# Saving a RenderTexture

Use `saveToFileAsync` after drawing to a Vulkan, Metal or GLES 3 target when the output must include those draws. Use `saveToFileAsNonPMAAsync` when the encoder needs straight RGB values. Both methods copy the color attachment at the requested position in the render command stream. A worker waits for completed pixels to become available, converts them if needed, and saves the file.

## Lua

```lua
local function saveFrame(rt, node, name)
    rt:beginWithClear(0, 0, 0, 0)
    node:visit()
    rt:endToLua()

    local accepted = rt:saveToFileAsNonPMAAsync(name, true, function(target, path, ok)
        if ok then
            print("Saved " .. path)
        else
            print("Could not save " .. path)
        end
    end)
    if not accepted then
        print("Save request rejected for " .. name)
    end
    return accepted
end
```

Call `saveFrame(rt, node, "frame.png")` on the main thread during update. For both methods, the supported forms are `(filename)`, `(filename, isRGBA)` and `(filename, isRGBA, callback)`. To receive a callback with the default alpha behavior, pass `true` as the second argument. The filename extension selects the format.

## C++

```cpp
// Call after target.end() and before drawing to the same target again.
bool saveFrame(cc::RenderTexture& target)
{
    return target.saveToFileAsync("frame.png", true,
        [](cc::RenderTexture*, std::string_view path, bool ok) {
            const std::string filename(path);
            std::fprintf(stderr, "%s %s\n", ok ? "Saved" : "Failed to save", filename.c_str());
        });
}
```

Include [RenderTexture.h](../cocos/2d/RenderTexture.h), `<cstdio>` and `<string>`. The engine retains the target through the callback. Copy the path before keeping it beyond the callback. Any objects captured by the callback must remain valid until it runs or is discarded.

## Choosing the output

- Supply a filename relative to the writable directory. Create any subdirectories first. PNG includes alpha by default. Set `isRGBA` to `false` to write RGB. JPEG uses the `.jpg` extension and always writes RGB.
- For a premultiplied pixel `(32, 64, 16, 128)`, the ordinary method preserves those channels. The non-PMA method saves `(64, 128, 32, 128)` if the source is marked premultiplied. Conversion happens on a private copy before any alpha removal. It leaves the texture unchanged.
- To save two draws in one frame, request a save after each draw and use different names. Reusing a name can overwrite an earlier result before its callback runs.

## Request lifetime

| Event | What the caller can rely on |
| --- | --- |
| The method returns `false` | The request was rejected. No callback will run. Check the backend, attachment and filename. |
| The method returns `true` | The request was queued. The file may still be absent. Every outstanding copy needs storage, roughly 4 bytes per pixel before encoding. The caller controls the backlog. |
| The callback receives `ok` | A later main-thread update delivers results in request order. A failed copy, cancelled submission or reported encoder error gives `false`. Wait for success before consuming the file. |
| Updates pause or the Director shuts down | Pausing defers callback delivery. Normal shutdown drains submitted writes and drops pending notifications. Do not depend on callbacks during teardown. |

The asynchronous methods support Vulkan, Metal and GLES 3. They require a copyable single-sample RGBA8 attachment with one layer and one mip level. Other backends reject these requests. The legacy `saveToFile` and `saveToFileAsNonPMA` methods remain available. They perform a synchronous read during rendering, can see an earlier draw, and call back with just the target and path even on a write failure. Use them only when those semantics are acceptable.

On GLES 3 the first request starts a worker that initializes a shared EGL context. The device copies each snapshot to a separate texture and flushes a fence. A dedicated thread waits for the fence and reads the pixels. A serial writer flips the rows and encodes the file. The snapshot, CPU pixels and queued writes can use substantial memory when requests arrive faster than the writer can finish.

The success flag reflects the image encoder's return value. The [libpng and libjpeg writers](../cocos/platform/Image.cpp) and the [iOS image writer](../cocos/platform/ios/Image-ios.mm) report short writes and errors when closing the file. A failed save can leave a partial file. A successful callback cannot guarantee durability or atomic replacement.

## Screen and node captures

`cc.utils:captureScreen(callback, path)` and `lstg.Snapshot(path)` take the visible
part of the default camera viewport. A final offscreen pass does not change this
region. On Vulkan, the copy runs after the frame's draws and before presentation.
On GLES 3 and Metal, the device replays queued draws before reading the screen.
The callback receives the encoder result and resolved path on the main thread.
Request at most one screen capture per draw, including requests without callbacks.

`cc.utils:captureNode(node, callback, scale)` visits the node at the next draw event.
The engine retains the node and copies the final target after scaling. A later
main-thread update delivers the RGBA image, or `nil` on failure. The scale
defaults to 1 and must be finite and positive. Request at most one capture per
node per draw. The callback can run after the node has changed again.

A second screen file request in the same draw is rejected. Its callback, if
provided, receives failure. A skipped draw fails a pending file request.
Director reset discards
pending notifications. The C++ screen image overload and `RenderTexture:newImage`
keep their existing synchronous callback timing.
