# Video playback on a Sprite

Use `video.Player` in Lua or `video::Player` in C++ to play a clip in the scene graph. The player is a `cc.Sprite`, so you can position, scale and layer it like any other sprite. Enable `-DCC_ENABLE_VIDEO_TEXTURE=ON` to build the module with the bundled FFmpeg libraries. Standalone cocos-x builds leave it off by default. The platform UI component `ccui.VideoPlayer` has a separate API. [Player](../cocos/video/VideoPlayer.h) · [Options and status](../cocos/video/VideoAsync.h) · [Lua bindings](../cocos/scripting/lua-bindings/auto/cclua_video_texture_auto.cpp)

## Play a clip in Lua

Use `createAsync` for scene playback. The caller opens the file through [FileUtils](file-utils.md). A worker probes the container and decodes frames. Attach the sprite to a running scene so the scheduler can present the first picture and subsequent frames. This example plays a silent clip with automatic decoder selection.

```lua
local function playClip(scene, path, x, y)
    local player = video.Player:createAsync(path)
    if not player then return nil end

    player:setPosition(x, y)
    player:setVideoEndCallback(function()
        print("Finished", path)
    end)
    scene:addChild(player)
    player:startPlayback()
    return player
end

local clip = playClip(scene, "movies/intro.webm", 480, 270)
if not clip then return end
```

A missing file or failure to create the worker can return `nil` immediately. Check `getAsyncSnapshot()` on later updates for failures during opening, decoding and presentation. Wait for the first picture before sizing the sprite to fit the screen.

```lua
-- Call from the scene's update until the first picture or an error.
local function checkOpening(player)
    local s = player:getAsyncSnapshot()
    if s.state == "failed" then
        print(s.error, s.errorStage, s.backendError, s.errorMessage)
        player:removeFromParent()
        return "failed"
    end
    if s.frame >= 0 then
        return "loaded", s.width, s.height
    end
    return "waiting"
end
```

The end callback runs on normal completion. The last picture stays visible by default. Use `setAutoRemove(true)` to schedule removal after the callback, or keep the player and call `startPlayback()` to replay. Node cleanup closes an async session. Detaching without cleanup suspends presentation and audio until the player reenters the scene.

## Choose playback options

Pass an options table as the second argument to `video.Player:createAsync(path, options)`. The player copies it at creation. Lua rejects unknown keys, invalid types and unsupported combinations. [Lua options and snapshot fields](../cocos/scripting/lua-bindings/manual/cclua_video_texture_types.hpp)

| Option | Lua path default | When to change it |
| --- | --- | --- |
| `mode` | `video.PlayMode.REALTIME` | Use `STEP` for a fixed time step, `FRAME` for one picture per tick or `MANUAL` for explicit control. |
| `audioEnabled` | `false` | Set to `true` for sound. Start in `REALTIME` and initialize the audio engine first. |
| `decodePolicy` | `video.DecodePolicy.AUTO` | Use `video.DecodePolicy.SOFTWARE` for frame export, a custom material or a reusable RGBA texture. |
| `hardwareQueueDepth` | `0` | Override the number of slots for direct GPU output. |
| `softwareQueueDepth` | `0` | Override the number of RGBA slots, including during fallback. |

For a synchronous first picture, use `video.Player:create(path)`. This opens and reads on the calling thread, starts in `STEP` mode and stays silent. Use `player:getDecoder()` to inspect the container and streams, for example `player:getDecoder():getVideoSize()`. A synchronous player's snapshot is `nil`. An async player keeps its decoder on the worker and returns `nil` from `getDecoder()`.

## Control playback and seek

Use `pausePlayback()` and `resumePlayback()` to keep your place. In automatic modes, `stopPlayback()` returns to the beginning and `startPlayback()` plays from the beginning. Hiding the sprite leaves playback running. Use `setPlayMode` to switch modes.

| Mode | How the picture advances |
| --- | --- |
| `REALTIME` | Silent playback follows scheduler time. With audio enabled, playback follows the media clock. Late frames can be skipped. |
| `STEP` | Each tick advances by a fixed interval. The default is 1/60 second. Use `setStep(1 / 30)` to advance 1/30 second per tick. |
| `FRAME` | Each tick requests the next decoded picture regardless of its duration. |
| `MANUAL` | Call `advance(seconds)` with a finite, nonnegative interval or `advanceFrame()` for the next picture. Automatic start and stop have no effect. |

For frame-by-frame inspection, wait for the first async picture and call `advanceFrame()` once per input event. Only one manual advance can be pending. A new request during opening, a seek or a pending advance can be ignored. [Playback logic](../cocos/video/VideoPlayback.cpp)

Use `seekTime(seconds)` for a position relative to the start of the clip. Pass a finite, nonnegative time within the known duration. `seekFrame(index)` estimates the time from the frame rate, so prefer `seekTime` for variable frame rates.

```lua
-- Pause a playing clip to preview a new position without sound.
local function requestPreview(player, seconds)
    player:pausePlayback()
    if not player:seekTime(seconds) then
        player:resumePlayback()
        return nil
    end
    return player:getAsyncSnapshot().generation
end

local pending = requestPreview(clip, 2.5)
```

For an async player, `true` means the worker accepted the seek. The old picture can remain visible while the state is `"seeking"`. If `pending` is set, check the snapshot on later updates. Handle `"failed"` and discard the request if `generation` changes. Once the player is `"ready"`, compare `seekActualSeconds` with `seekTargetSeconds` to see where decoding landed. A seek to the exact end can finish without a picture. Call `resumePlayback()` to continue from the preview.

## Play sound

Call [`cc::AudioEngine::init()`](../cocos/audio/AudioEngine.h) in the host before opening the first clip with sound. This example plays the soundtrack at half volume.

```lua
local movie = assert(video.Player:createAsync("movies/intro.mp4", {
    audioEnabled = true,
}))
movie:setAudioVolume(0.5)
scene:addChild(movie)
movie:startPlayback()
```

`setAudioVolume` clamps finite values to the range 0–1. `setAudioMuted(true)` silences playback while the clock continues. An audio-enabled session follows samples consumed by the device, independently of scheduler `timeScale`. With no audio track or when audio ends first, playback continues on a 1× monotonic clock. A selected track that fails to decode or play produces an error.

Leaving `REALTIME` stops audio. Returning to it seeks to the current media position and buffers sound again. Scene exit and audio engine suspension also pause progression. Call `closeAsync()` for terminal shutdown and let workers exit before `cc::AudioEngine::end()`. A closing session reports `"closing"` until the worker exits, then `"closed"`.

## Play transparent WebM and save a frame

Use 8-bit VP9 Profile 0 (4:2:0 SDR) in WebM with the video track tagged `alpha_mode=1`. Each transparent picture carries a VP9 mask in `BlockAdditional` ID 1. The player pairs the mask with its color picture and uses the mask's luma directly as straight alpha, from 0 (transparent) to 255 (opaque). The synchronous and async players recognize the track automatically. [VP9 mask handling](../cocos/video/ffmpeg/Vp9Alpha.cpp)

If the clip looks opaque, check both the tag and the block data. A picture without a mask is opaque. Invalid mask data or mismatched dimensions cause a decode error. AV1 alpha is unsupported.

Use `AUTO` and the standard sprite for playback. To save the decoded pixels, select `SOFTWARE` when opening the clip and supply a writable PNG path. This example keeps the first picture visible until you advance it.

```lua
local preview = assert(video.Player:createAsync("movies/effect.webm", {
    mode = video.PlayMode.MANUAL,
    decodePolicy = video.DecodePolicy.SOFTWARE,
}))
scene:addChild(preview)

-- Call once from a later update when the preview is ready.
local function savePreview(pngPath)
    local s = preview:getAsyncSnapshot()
    if s.state == "ready" and s.frame >= 0 then
        preview:saveCurrentFrame(pngPath)
    end
end
```

`saveCurrentFrame` writes the current CPU image and preserves alpha in PNG. It returns no success flag and skips a picture available only as a native GPU image. To include sprite transforms or other scene content, draw the nodes into a [RenderTexture](render-texture.md).

## Check hardware decoding and GPU output

`AUTO` can use hardware for H.264, HEVC, VP9 and AV1. For a portable starting point, use progressive 8-bit 4:2:0 SDR video with fixed even dimensions, no crop and BT.601 or BT.709 color. The player does not tone-map HDR to SDR. Actual support depends on the codec profile, dimensions, driver and renderer.

Direct output lets the sprite use GPU images without CPU readback. Transparent VP9 needs a second decoder for the mask.

| Platform | Async hardware playback | GPU composition for transparent VP9 |
| --- | --- | --- |
| Windows | D3D11VA accepts 8-bit H.264 and 8/10-bit HEVC, VP9 and AV1. Direct Vulkan sharing requires the same adapter. | The video processor converts color to shared RGBA. A pixel shader writes the mask into alpha. |
| Linux | VA-API can export NV12 and P010 surfaces through DMA-BUF for Vulkan. | The sprite samples color Y and UV plus the mask's Y plane. |
| Android | MediaCodec and Vulkan support 8-bit H.264, HEVC Main, VP9 Profile 0 and AV1 Main on compatible devices. | Two decoders supply paired AHardwareBuffer images. The sprite samples both in one draw. |
| Apple | VideoToolbox and Metal can use 8/10-bit IOSurface-backed pixel buffers. | Metal samples two color planes and one mask plane through three texture views. |

Windows and Linux can retain hardware decoding and read back pixels when direct sharing is unavailable. Software recovery needs enough memory for the RGBA queue and a matching decoder. For example, the bundled Windows and Apple builds lack a standalone AV1 software decoder, so an unsupported AV1 clip can fail to open. [Platform requirements and fallback](../cocos/video/README.md)

Read the snapshot after a picture appears and again after a seek or recovery. The delivery path can change during playback.

| Snapshot field | How to interpret it |
| --- | --- |
| `hardwareVideo` | Windows, Linux and Apple check the current picture for hardware decoding. Android reports hardware selection. |
| `hardwareQueueCapacity` | A positive count indicates a direct output queue. Check this together with `hardwareVideo` to distinguish direct hardware playback from CPU readback. |
| `softwareQueueCapacity` | A positive count indicates RGBA delivery. Both software decoding and hardware readback can use it. |
| `softwareFallback` | Stays true after a switch to software. Opening directly in software leaves it false. |
| `directUploadFrames` | Counts RGBA frames uploaded through mapped Vulkan buffers on Android. These uploads can occur during software decoding. |

## Diagnose playback stalls

`getAsyncSnapshot()` returns a table in Lua and a `std::optional<video::AsyncVideoSnapshot>` in C++. Lua uses strings such as `"buffering"` for the corresponding C++ enum `video::AsyncVideoState::Buffering`. A paused player can still be `"ready"`.

| Question | What to inspect |
| --- | --- |
| Has a picture appeared? | `frame` and `seconds` start at −1 and describe the last presented picture. `mediaSeconds` tracks playback time and can move ahead of that picture. |
| Is the worker keeping up? | Compare `bufferedFrames` (ready pictures) and changes in `skippedFrames` over several updates. Check `bufferedAudioSeconds` and `audioUnderruns` for sound. |
| Which clock is active? | Read `clock` and `clockValid`. Check `latencyValid` before using `outputLatencySeconds`. `audioState` distinguishes `"disabled"` from `"no_track"`. |
| Why did playback stop? | `"ended"` signals normal completion. For `"failed"`, log `error`, `errorStage`, `backendError` and `errorMessage`. `"frame_budget"` indicates insufficient frame storage. |

Omit either queue depth or set it to zero for automatic sizing. Each depth counts the current picture as one slot. At 3840 × 2160, automatic sizing gives five direct slots or two RGBA slots. The automatic RGBA queue allows up to three slots within 64 MiB.

To absorb short stalls, set the relevant depth to an integer from 2 through 18 when creating the player. **An explicit depth bypasses that queue's automatic memory budget.** Four 3840 × 2160 RGBA pictures alone require about 127 MiB. `allocatedFrameBytes` counts allocated RGBA data and padding. Decoder surfaces, GPU textures and other storage cost extra. Setting only `hardwareQueueDepth` keeps the automatic RGBA limit on fallback.

## Play a stream in C++

Use `video::Player::createAsync(path)` for the same defaults as Lua. For an existing `cc::io::StreamPtr`, supply an open, readable, seekable stream at offset zero and give the worker exclusive use of its cursor. Both `PlaybackOptions{}` and the stream overload without explicit options default to silent `STEP` playback. This example enables sound after the host has initialized the audio engine.

```cpp
#include "video/VideoPlayer.h"
#include <utility>

cc::IntrusivePtr<video::Player> playStream(cc::Node& parent, cc::io::StreamPtr source)
{
    video::PlaybackOptions options;
    options.mode = video::PlayMode::REALTIME;
    options.audioEnabled = true;
    auto player = video::Player::createAsync(std::move(source), {}, options);
    if (player)
    {
        parent.addChild(player);
        player->startPlayback();
    }
    return player;
}
```

In the stream overload, the second argument is an optional cancellation function. For a stream that can block indefinitely, supply a thread-safe function that unblocks the operation and returns promptly. Otherwise shutdown waits for the current read, probe or seek to return. Use `Player::createFromStream` for synchronous sprite playback.

## Read pixels in C++

For thumbnails or offline processing, open a [Decoder](../cocos/video/VideoDecoder.h) with `video::Decoder::create(path)` or `createFromStream(source)`. Call `setup()` once for the original dimensions or `setup(targetSize)` to resize. Include the decoder header explicitly when using methods on `Player::getDecoder()` as well. This example copies the first RGBA picture before the decoder releases its buffer.

```cpp
#include "video/VideoDecoder.h"
#include <cstddef>
#include <cstdint>
#include <vector>

std::vector<std::uint8_t> firstPicture(const std::string& path)
{
    auto decoder = video::Decoder::create(path);
    if (!decoder || !decoder->setup() || decoder->getReadFormat() != AV_PIX_FMT_RGBA)
        return {};

    std::uint8_t* pixels = nullptr;
    if (decoder->readFrame(&pixels) != video::Decoder::ReadResult::FrameReady)
        return {};

    const auto size = decoder->getVideoTargetSize();
    const auto bytes = static_cast<std::size_t>(size.width) *
                       static_cast<std::size_t>(size.height) * 4;
    return {pixels, pixels + bytes};
}
```

The pointer from `readFrame` stays valid until the next read, seek or close. `NeedInput` allows another attempt. `EndOfStream` and `Error` distinguish completion from failure. `readFrameAt(seconds, &pixels)` returns at most one picture and can report `NeedInput` when the next picture is still in the future.

On a successful `decoder.seekTime(seconds, actualSeconds)`, the next read returns the first picture at or after the requested time. Sequential sources work for containers that support sequential demuxing. Seeking also requires support from the stream and demuxer.
