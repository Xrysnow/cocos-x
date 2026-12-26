# Video textures

Configure cocos-x with `-DCC_ENABLE_VIDEO_TEXTURE=ON` to build basic video
playback into `cocos2d` using the bundled FFmpeg 9.0 lite libraries.

Include `video/VideoPlayer.h` to play video through a sprite, or
`video/VideoDecoder.h` to access decoded frames directly. Standalone cocos-x
builds leave this option off by default. This option is independent of the
platform-native `cocos2d::ui::VideoPlayer`.

Include `video/VideoDecoder.h` explicitly when calling methods on the
Decoder returned by a Player. `FFInfo.h` supplies the metadata returned by
`Decoder::getInfo()`. The decoder and metadata headers require FFmpeg's
libavutil types.

Path factories use `cocos2d::io::FileStream::open()` with the FileUtils search
paths. `Decoder::openStream`, `Decoder::createFromStream` and
`Player::createFromStream` accept an existing `cocos2d::io::StreamPtr` at
offset zero. Use a fresh stream for each session and keep other users off its
cursor until the decoder closes. The decoder retains the source for the
session. Hosts can pass a memory stream over an owned resource snapshot.

The decoder can read synchronous sequential sources when the container
supports sequential demuxing. Player stream inputs need the Seek capability
for stop and replay. Custom AVIO accepts a single input, and a container's
demuxer still determines whether a media timestamp can be sought.

Shared playback and frame interfaces live in `video/`. The FFmpeg demuxer,
codecs, hardware helpers and frame queues live in `video/ffmpeg/`.
`video/android/` contains the AHardwareBuffer, Vulkan upload and Android AV1
paths. `video/apple/` contains VideoToolbox frame handling and the Metal
sprite shader. `video/windows/` contains D3D11VA frame validation, CPU
readback and Vulkan sharing. `video/linux/` imports VA-API surfaces into
Vulkan through DMA-BUF. `VideoCommon.h` provides logging and FFmpeg compatibility.

`VideoPlayback` owns the decoder, playback state, and media time. It
accepts caller-provided ticks and reports frames, end of stream, and
errors. `VideoPlayer` connects this session to the scene scheduler and
presents frames on its sprite.

Player controls are `startPlayback`, `pausePlayback`, `resumePlayback`,
`stopPlayback`, and `seekFrame`. Set `video::PlayMode::MANUAL` in C++
or `video.PlayMode.MANUAL` in Lua to use `advance(seconds)` and
`advanceFrame()`. These methods drive the video explicitly. Time-based steps use
compensated addition so repeated fractional steps keep their PTS boundary.
Frame advances and seeks reset the accumulated rounding correction.

## Video color

For SDR YUV input, CPU conversion and Android Vulkan sampling choose the
matrix and range independently. Each field comes from the decoded frame,
then the stream. Missing matrix coefficients default to BT.709 at widths
of at least 1280 or heights above 576, and BT.601 otherwise. Missing range
defaults to limited, with full range for JPEG YUV formats.

The shared matrices are BT.601 (BT.470BG and SMPTE 170M), BT.709 and BT.2020
non-constant luminance. Android direct output declines unsupported stream
matrices. The software converter reuses its libswscale context until input,
output or conversion settings change. Vulkan applies the matrix and range
during sampling. Rounding and chroma reconstruction can still differ.
This policy does not convert primaries, transfer functions or HDR to SDR.

## Android Vulkan RGBA uploads

Software playback on a Sprite can convert straight into a persistently
mapped Vulkan transfer buffer. This applies to synchronous players, async
players with or without audio and software recovery. The texture is a
normal RGBA texture, including for screenshots and custom materials.
Public Decoder reads still use a mutable CPU image.

The renderer keeps each source alive through the back buffer's GPU fence.
If the pool is full, mapping is unavailable or the texture is incompatible,
the normal CPU upload path handles the frame. No per-frame GPU wait is
added to the decoder. The async snapshot's `directUploadFrames` counts
direct uploads queued in this session, including previews and seeks.
It excludes AHardwareBuffer sampling and does not count display refreshes.

## Async playback and decoder selection

`video.Player:create(path)` keeps the synchronous first frame and decoder.
Use `video.Player:createAsync(path [, options])` for background decoding.
The path overload defaults to REALTIME, silent playback and AUTO selection.
The factory returns nil if it cannot open the file or create a worker.
Use `getAsyncSnapshot()` to check subsequent failures and frame availability.

```lua
local player = assert(video.Player:createAsync("intro.mp4"))
scene:addChild(player)
player:startPlayback()
-- Check from a later update, after attaching the player.
local status = player:getAsyncSnapshot()
if status.state == "failed" then
    print(status.error, status.errorMessage)
end
```

To enable sound, initialize the audio engine and pass `{audioEnabled = true}`.
The optional `mode` field takes a `video.PlayMode` value. Audio requires REALTIME.
Use `seekTime(seconds)` to request a seek and `closeAsync()` to shut down.
A synchronous player's snapshot is nil. An async player's decoder is private.

`video.DecodePolicy.AUTO` tries MediaCodec and AHardwareBuffer for supported
Android Vulkan Sprites, including sessions with sound. Use fixed-size 8-bit
4:2:0 SDR H.264, HEVC Main, VP9 Profile 0 or AV1 Main with a full frame.
Auto checks the preferred system decoder for the MIME type and dimensions,
the FFmpeg MediaCodec decoder and the Vulkan output path. Both playback
workers use the same software selection on opening or recovery. AV1 uses
libdav1d or libaom when linked. Otherwise, with FFmpeg's built-in `av1`
decoder present, Android can use `c2.android.av1.decoder` with planar
8-bit CPU output. If neither software option is available, AV1 hardware
failure ends playback with an error. `hardwareVideo` reports hardware selection and
`softwareFallback` records a switch to software during playback. A slow
restart can stall if the prepared images run out.

Android direct output accepts an aligned hardware buffer if its crop lies
inside the allocation and exactly matches the fixed video dimensions. Vulkan
imports the physical extent. Sprite texture coordinates cover the visible
rectangle. Freeing a queue slot releases its image reference immediately.
The current texture and submitted draws retain their own references.

For transparent VP9 on Android, AUTO feeds two MediaCodec decoders and
matches each WebM block to its color and mask outputs by timestamp. The
second Surface opens on the first mask. Both ImageReaders use PRIVATE
buffers with GPU sampling and video encode usage. The latter selects a
layout that preserves the bottom-right tile on the Redmi K50 at 4K.
The player does not encode frames. The Vulkan Sprite uses two immutable
samplers. The mask's identity conversion supplies full-range luma as
straight alpha, with no CPU readback. Missing masks select the opaque
shader. If the second decoder or the paired output fails, AUTO can
recover through software. Synchronous reads use software for tagged VP9.

On Windows, AUTO requests D3D11VA for both silent and audio-enabled
asynchronous Sprites. The supported inputs are H.264 8-bit and HEVC, VP9
or AV1 8/10-bit 4:2:0. The driver must accept the actual stream. On the
Radeon 1002:13c0, H.264 with both dimensions above 4080 bypasses D3D11VA
because the decoder can return corrupt output without reporting an error.

For VP9 WebM with `alpha_mode=1`, the player decodes the VP9 mask in
`BlockAdditional` (ID 1) alongside its color picture. It copies the 8-bit
mask luma directly to straight RGBA alpha. Missing masks leave the picture
opaque. A malformed ID 1 payload or a size mismatch is a decode error.
Seeking flushes both decoders. With audio, the worker seeks to a video
keyframe for preroll or reopens the stream at the beginning.
`saveCurrentFrame` preserves alpha in PNG files.

On Windows, asynchronous AUTO decodes both pictures on the same D3D11VA
device when supported. For progressive SDR BT.601/709 on Vulkan, the D3D11
video processor reads the decoder array slice and writes one shared RGBA
texture per player.
For transparent VP9 the renderer also copies the mask slice into a reusable
NV12 texture on the GPU. A pixel shader loads its R8 luma view at integer
coordinates and writes only alpha, under the same keyed mutex as the color
blit. The FFmpeg frame retains both slices until those commands are issued.
The Sprite samples the shared RGBA texture directly. This avoids CPU readback,
swscale and a texture upload. The GPU still converts YUV to RGBA.
Both devices must have the same LUID and the Vulkan driver must support
Win32 external memory and keyed mutexes. If sharing or the required alpha
pass is unavailable at open (including GLES3, missing system D3DCompiler
or unsupported NV12 views), the worker uses D3D11VA with CPU readback
and the normal RGBA queue budget. A subsequent decode or presentation
failure requests software recovery. The bundled Windows build has no
AV1 software decoder and can return an error in that case.
For tagged VP9, SOFTWARE uses the bundled VP9 decoder for both pictures.
Outside Windows, Linux, Android Vulkan and Apple Metal, tagged VP9 uses
software decoding even in AUTO.

On Windows, `hardwareVideo` and synchronous `isVideoDecoderHardware()`
refer to the current picture. The player validates its D3D11 format,
frames context, owning device, decoder binding and array slice. The
synchronous path always returns CPU pixels and preserves this information
across readback. The flag is false before delivery, while seeking, after
close and on failure. For direct output also check that
`hardwareQueueCapacity > 0`. Use SOFTWARE if you need CPU pixels for
`saveCurrentFrame` or a custom material, including for transparent VP9.

On Linux, AUTO can use VA-API for silent and audio-enabled Sprites. With
Vulkan 1.1 or newer and support for DMA-BUF, external memory file
descriptors, DRM format modifiers and foreign queues, the asynchronous
player tries to import the two planes of an uncropped NV12 or P010 frame.
The Sprite samples the planes directly and applies the BT.601 or BT.709
matrix and frame range. The decoder surface stays alive until the GPU
finishes using it. This path does not provide HDR tone mapping.

For transparent VP9, the second decoder shares the color decoder's VA-API
device. The player exports both surfaces as DRM PRIME frames and imports
the mask's NV12 luma as a third R8 texture. The fragment shader samples it
at the same integer coordinates as color luma, without a range conversion.
Both surfaces stay on the GPU. Pictures without a mask use the two-plane
shader. If either export or import fails, the readback path converts the
color and copies the matching mask into the same RGBA frame.

If a plane cannot be imported, the worker keeps queued pictures, retries
the pending frame through CPU readback and uses the RGBA queue for the
rest of the session. The synchronous decoder always returns CPU pixels.
`hardwareVideo` describes the displayed frame, including hardware frames
read back to the CPU. Check `hardwareQueueCapacity` for the active delivery
path. Select SOFTWARE for frame export or a custom material. Linux builds
can enable `CC_VIDEO_DAV1D` for AV1 software fallback with libdav1d.

On Apple Metal, AUTO requests VideoToolbox for H.264, HEVC, VP9 and AV1
through the bundled FFmpeg decoder. Both silent and audio-enabled async
Sprites accept fixed, even dimensions with no crop, SDR BT.601 or BT.709
and 4:2:0 video. The shader uses the pixel buffer range and point-samples
the two IOSurface planes as R8/RG8 or R16/RG16 for high-aligned 10-bit
samples. Both views and the pixel buffer stay alive until the last Metal
command buffer that sampled them completes. PQ and HLG are excluded.

For 8-bit VP9 WebM with alpha, a second hardware-only VideoToolbox
session uses the color decoder's device. Metal samples the mask's Y
plane as R8Unorm in the same draw, without range expansion or CPU
readback. Both pixel buffers and all three views share a lifetime.
Frames without a mask use the two-plane shader. Synchronous reads and
SOFTWARE decode both pictures on the CPU.

With audio, Apple software playback of tagged VP9 uses the same timing
tolerance as native playback. When only two RGBA slots fit, the decoder
can prepare a pair while waiting for an upload slot. This does not
increase the number of RGBA buffers. For sustained 4K60, prefer AUTO.

An unsupported format can select software immediately. Decoder or import
failure during playback requests software recovery subject to the RGBA
budget and decoder availability. The bundled Apple build has no standalone
AV1 software decoder. An unsupported AV1 stream can fail to open.

On Apple, `hardwareVideo` becomes true only for a current picture delivered
by the same hardware-only VT device. The bundled ad500d5-avbuild decoder
(libavcodec 63.1.101) sets RequireHardwareAcceleratedVideoDecoder for all
four codecs when AV_HWACCEL_FLAG_ALLOW_SOFTWARE is clear. FFmpeg owns the
session. The player verifies the build, policy and device identity of
both pictures when a mask is present.
A different build requires revalidation before it can report true.

A positive `hardwareQueueCapacity` indicates native delivery. The flag stays
false while opening or seeking, on failure, software recovery or close,
and when hardware execution cannot be established. A paused or ended player
can still report true for its last picture. Check the new frame after a seek.
For an independent check, compare the player PID and codec with CoreMedia
VTDecompression session diagnostics.

Set `PlaybackOptions::hardwareQueueDepth` in C++ or `hardwareQueueDepth`
in the Lua options table when creating an asynchronous player. Omit it or
use zero for automatic sizing. An integer from 2 through 18 sets the exact
number of slots, including the current picture. Other values are
rejected at creation. The player copies the options and has no runtime
queue setter. The same capacity applies across seeks and mode switches.

```lua
local player = assert(video.Player:createAsync("intro.mp4", {
    audioEnabled = true,
    hardwareQueueDepth = 4,
    softwareQueueDepth = 2, -- also applies if AUTO switches to RGBA
}))
scene:addChild(player)
player:startPlayback()
-- Inspect on a later update once the worker has opened the stream.
local s = player:getAsyncSnapshot()
print(s.hardwareQueueCapacity, s.softwareQueueCapacity, s.bufferedFrames)
```

Automatic sizing divides the area of 18 Full HD pictures by the video
picture area, rounds up and clamps to 2–18 slots. For 3840×2160 this gives
five slots. For macOS VP9 up to 8192 × 4608 pixels in area, automatic
sizing reserves at least three slots so the worker can prepare a second
picture while the current one is visible. Explicit depths override the
automatic resolution budget on all supported platforms. A depth of
18 gives one current picture and up to 17 ready pictures even at 4K.
The caller must allow for the native images, decoder and in-flight draws.
Device allocation or decoder setup can still fail.

`hardwareQueueCapacity` reports the effective slot count for direct output
on Android, Linux and Windows Vulkan and on Apple Metal. It is zero before
the queue opens, during CPU readback or software playback, after closing,
and on other platforms. `bufferedFrames`
counts ready pictures. The software frame budget remains independent.

During REALTIME playback direct output can select the next picture up to
half a PTS interval early (at most 1/120 s). A timed seek uses the selected
picture's duration for that bound and preserves the exact decoder landing.
Both the worker and the presenter discard a direct picture only when its
successor is late by 1.5 PTS intervals (at most 25 ms). This absorbs tick
jitter without changing the media clock. For silent Surface playback, delayed
decoder output at end of input is delivered one picture at a time.

On direct output the texture identifies an external image. For frame export,
reusing a regular RGBA texture or a custom material, choose software decoding
before opening the session.

```lua
local player = video.Player:createAsync("intro.mp4", {
    decodePolicy = video.DecodePolicy.SOFTWARE,
    softwareQueueDepth = 6,
    audioEnabled = true,
})
```

In C++, `Player::createAsync(path)` has the same defaults as Lua.
`PlaybackOptions::decodePolicy` accepts `DecodePolicy::Auto` (default) and
`DecodePolicy::Software`. The stream overload keeps its STEP mode default.

`Player::createAsync(stream, cancel)` is a C++ entry point for prefetching
video on a worker. Pass a readable, seekable stream at offset zero with a
dedicated cursor. Ordinary file and memory streams use cooperative shutdown,
which waits for the current stream operation to return. An optional thread-safe
cancel hook can unblock pending operations and must return promptly. The hook
may run during a read, probe or seek. The worker retains the stream and owns the
decoder. Lua and rendering stay on the Player's thread.

Attach the returned Player to a running scene to publish frames. Opening and
seek return before the first or landing frame appears. Poll `getAsyncSnapshot()`
for state, errors, metadata and the last presented frame. `getDecoder()` returns
null for this entry point. A MANUAL advance can wait for a frame, and the session
accepts one pending MANUAL advance at a time. `closeAsync()` requests terminal
shutdown. The snapshot changes from `Closing` to `Closed` after worker exit.
If an input operation remains blocked, the session remains `Closing` and process
shutdown waits for the worker. File opening is performed by the caller before
passing its stream to `createAsync()`.
Node cleanup also closes the session. Detaching without cleanup pauses delivery
and audio output, and reattaching preserves the user's play/pause intent.
The scene enables playback on the first scheduled tick after entry. Prefetch
can run earlier without advancing the device clock during scene startup.

### Software frame queue

Set `PlaybackOptions::softwareQueueDepth` in C++ or `softwareQueueDepth`
in Lua at creation. Omit it or use zero to keep the default of up to three
RGBA slots. Integers from 2 through 18 request a smaller or larger queue.
The same setting applies to silent and audio playback, including software
selection by AUTO and recovery from direct output. It does not force a
decoder, change synchronous playback or affect the audio and packet queues.
Both depth options are validated at creation and stay fixed for the session.

Automatic sizing keeps the 64 MiB budget, including FFmpeg padding, mapped
upload buffers and room for a heap fallback per slot. At 3840×2160 it allows
two slots. Automatic opening or recovery fails with `frame_budget` if two
frames cannot fit. The current picture occupies one slot for screenshots.

**Explicit depths bypass the 64 MiB budget for both RGBA slots and mapped
uploads.** The caller is responsible for memory use. Each RGBA frame needs
`width × height × 4 + AV_INPUT_BUFFER_PADDING_SIZE` bytes. At 3840×2160,
18 frames alone need about 570 MiB. Vulkan can also retain two extra mapped
buffers for in-flight uploads, and heap buffers can coexist with mappings.
Memory is allocated on demand and playback can fail under memory pressure.
Each depth applies independently. Setting only `hardwareQueueDepth` keeps
the automatic software budget on fallback.

`softwareQueueCapacity` reports the effective RGBA slots. It is zero before
the queue opens, during direct output and after closing. During recovery,
`bufferedFrames` may also count remaining native pictures until they drain.
The snapshot reports allocated RGBA payload including padding in
`allocatedFrameBytes`. Codec storage, the GPU texture and allocator overhead
are separate. The audio worker's limit on a pending raw decoder frame is
independent of the RGBA queue. The default worker skips audio decoding and
reports the container's audio track count.

## Opt-in audio (C++)

Initialize `cocos2d::AudioEngine` before starting an audio session, then use the
three-argument overload:

```cpp
auto player = video::Player::createAsync(std::move(stream), {},
    {video::PlayMode::REALTIME, true});
if (player) {
    scene->addChild(player);
    player->startPlayback();
}
```

The two-argument stream overload and synchronous Lua factory stay silent. Audio
requires REALTIME when creating the session. Changing to STEP, FRAME or MANUAL
stops audio and rebases the decoder. On direct output it uses the
displayed picture while video is active. Returning to REALTIME seeks to the current
media position and prebuffers again. `setAudioVolume` accepts finite values,
clamps to [0, 1], and multiplies with the engine's master gain. `setAudioMuted`
only changes gain. It does not stop consumption or change the clock.

When seeking a direct AV1 stream with audio, the decoder anchors positive
preroll on a video keyframe. At the origin the audio priming packet is
preserved. Before feeding either decoder, the worker uses the container
index to find a video keyframe, keeping all audio preroll. A keyframe
just after the requested time can itself be the first eligible picture.
The nominal frame interval only bounds the search. Each skipped video
packet must have a PTS before the target, and the selected packet must
match the indexed timestamp and carry a key flag. A mismatch or the
lookahead limit (384 reads or 8 MiB of queued data) restores the original
preroll once. Without an index the original preroll runs directly.
Pictures before the target are discarded. The worker keeps the first
Surface picture of a seek until the player takes it, even if audio has
already advanced past a short frame.
The bounded wait for a Surface picture starts with the first playable PCM
after reset, so decoding preroll does not consume that wait.

An opted-in REALTIME session follows the audio device's consumed samples at
normal speed. Scheduler `timeScale`, including zero, does not scale this clock.
With no audio track, or after the audio ends before video, it continues on a
1x monotonic clock. Pause/resume, scene exit/entry and audio-engine background
suspension gate progression; hiding the sprite does not. A standalone
`VideoPlayback` caller must supply its own scene gate with `setSceneActive`.

`AL_SOFT_source_latency` is optional. When its procedure is available and the
query succeeds, `AudioCalibrated` uses the measured latency. Otherwise playback
continues with core OpenAL sample offsets as `AudioUncalibrated`, with unknown
output latency. This reports device-consumption time, not a physical speaker
or screen synchronization guarantee. The `seconds` snapshot field remains the
last presented video PTS; `mediaSeconds` is the active media clock. Snapshots
also report clock validity, selected audio stream, suspension, buffer occupancy,
underruns, seek target/landing, and structured decoder/output failures.

The worker owns joint FFmpeg demuxing/decoding and a private OpenAL QUEUE source.
PCM is converted to 48 kHz stereo S16, in blocks of at most 20 ms. Start and
underrun recovery normally prebuffer 100 ms. Playback can start sooner with a
nonempty queue if the track ends or short blocks fill all ten AL buffers.
The combined PCM limit is 200 ms. Compressed packets have a separate
16 MiB/512-packet limit. Oversized frames, pathological interleaving and
unsupported timestamps/formats fail explicitly instead of creating unbounded
queues or silently disabling audio.
No-track input is valid; a selected track that cannot decode or output is an
error. Codec and resampler tails drain before audio completion is reported.

`seekTime(seconds)` accepts finite nonnegative media times within a known
duration, including its exact endpoint. The bool reports request acceptance;
asynchronous landing or failure appears in the snapshot. Seek invalidates old
audio and video generations immediately. Paused seeks publish a preview without
starting sound. `seekFrame` remains an estimated convenience for constant-rate
content. Device-context rebuilds invalidate the private source and trigger an
internal seek from the last valid media position; failure is observable.

Close video sessions and release their workers before `AudioEngine::end()`.
The cancellation hook is needed if a custom stream can remain blocked during
shutdown. Engine end/init is not a session restart interface. This host ordering
is required; device-generation checks protect late source destruction but do
not replace closing video sessions.

The monotonic clock and worker starvation timers exclude time spent in
app or audio-session suspension. The engine records the combined suspension
interval even if a read spans both transitions. Foreground time blocked in
I/O still counts, so real-time playback may skip overdue frames on return.
The suspension flag in the snapshot follows the engine while the worker sleeps.
