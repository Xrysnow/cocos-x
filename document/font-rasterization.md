# Font rasterization for labels

Use `cc::Label::createWithFont` in C++ or `cc.Label:createWithFont` in Lua to draw UTF-8 text from a font file. Choose bitmap coverage for text drawn at a fixed size, or a distance field for text that scales or needs an outline. Labels lay out the text immediately when measured. By default, the text and its decorations first appear together in the frame when every glyph in the current string is ready. [Label API](../cocos/2d/Label.h) · [Font rendering API](../cocos/2d/font/FontRendering.h)

## Create a label and prefetch its digits in Lua

A score counter can warm all ten digits while it still displays zero. Pass the path of a font packaged with the application and keep the returned ticket in the scene while the request is pending.

```lua
local function createScore(parent, fontPath)
    local fonts = cc.FontRendering:getInstance()
    local status = fonts:inspectFont(fontPath)
    assert(status == cc.GlyphStatus.Ready, "Cannot open score font: " .. tostring(status))

    local label = assert(cc.Label:createWithFont(
        { name = fontPath, size = 24 }, "0", cc.FontRasterMode.Bitmap))
    parent:addChild(label)
    return label, label:prefetchGlyphs("0123456789")
end
```

Call `ticket:poll()` from a later update. Its `total`, `ready` and `failed` fields count distinct glyphs. `status` is `Pending` while work remains and no error has occurred, `Ready` when all requested glyphs are ready, or an error such as `Busy` when a request cannot be admitted. Call `ticket:cancel()` if the scene no longer needs the prefetch. Other labels can still use work they requested for the same glyph. Prefetching leaves the label's string alone, and a completed ticket allows idle atlas entries to be evicted. [Ticket and request handling](../cocos/2d/font/FontRendering.cpp)

`name` is a path resolved through `FileUtils`. The file must have a scalable SFNT face with a Unicode character map and TrueType (`glyf`) or OpenType CFF/CFF2 outlines. Collections use the first face. `inspectFont` distinguishes a missing file (`FileNotFound`), an unsupported face (`UnsupportedFont`) and a color font (`UnsupportedColorFont`). For an installed font family, use `createWithSystemFont`. System-font, BMFont and character-map labels report `NotFileFont` for glyph prefetch and synchronous preparation. [Face loading](../cocos/2d/font/internal/FontFace.cpp) · [Face validation](../cocos/2d/font/internal/raster/GlyphRasterizer.cpp)

## Choose a raster mode

| `FontRasterMode` | When to use it | What the renderer samples |
| --- | --- | --- |
| `Bitmap` (default) | Small UI text drawn at its layout size. | FreeType renders an 8-bit coverage mask at the requested pixel size. |
| `Sdf` | Scalable text, outlines and glows. | A single-channel signed distance field. The shader reconstructs the edge at the midpoint of the field. |
| `Msdf` | Enlarged lettering with sharp corners. | A multi-channel signed distance field encodes edges in RGB. The shader takes the median of the three channels to recover the contour. |

The requested size in pixels per em is the font size in points multiplied by the content scale factor. SDF and MSDF rasterize at 32 pixels per em for requests up to 32, at 48 for requests above 32 through 48, and at 64 for larger requests. Labels using the same face, glyph, mode and tier share the atlas entry while retaining their own layout size. [Raster size selection](../cocos/2d/font/internal/raster/GlyphRasterizer.cpp) · [Distance field generation](../cocos/2d/font/internal/raster/DistanceField.cpp) · [Glyph shader](../cocos/renderer/shaders/font_glyph.frag)

Choose the mode at creation. `setFontConfig` changes the file and size on an existing label. To add an outline later, create the label in `Sdf` or `Msdf` mode and call `enableOutline`. The legacy `createWithTTF(TTFConfig, ...)` overload selects `Sdf` when `distanceFieldEnabled` is set or `outlineSize` is positive, and `Bitmap` otherwise. [Label factories and effects](../cocos/2d/Label.cpp)

## Measure text or draw it in the current frame

For layout, call `label:measureText(text)` to get a size in points using the label's wrapping, dimensions and overflow settings. The call leaves the displayed string alone and requires no glyph upload. `label:getFontMetrics()` returns `ascent`, `descent` and `lineHeight` in points. These Lua methods return `nil` on failure. Their C++ equivalents fill an output argument and return `bool`. [Layout and measurement](../cocos/2d/label/FontLabelLayout.cpp) · [Lua bindings](../cocos/scripting/lua-bindings/manual/base/cclua_font_manual.cpp)

For a one-off render texture capture, call `prepareGlyphsNow()` on the engine thread during an active frame, before the renderer executes its queue. It may block for worker results and texture uploads. On `Ready`, the current text's glyphs are held through the end of the frame. This example assumes the label is positioned in the target's coordinates.

```cpp
#include "2d/Label.h"
#include "2d/RenderTexture.h"
#include "base/Director.h"

cc::GlyphStatus captureLabel(cc::Label& label, cc::RenderTexture& target)
{
    const auto status = label.prepareGlyphsNow();
    if (status != cc::GlyphStatus::Ready)
        return status;

    auto* renderer = cc::Director::getInstance()->getRenderer();
    target.beginWithClear(0, 0, 0, 0);
    label.visit(renderer, cc::Mat4::IDENTITY, cc::Node::FLAGS_TRANSFORM_DIRTY);
    target.end();
    return status;
}
```

For nonempty glyph requests, an inactive frame returns `DeviceUnavailable` and a renderer already executing commands returns `Busy`. Retry transient failures in a later drawable frame. For a label that regularly needs its glyphs on first draw, set `GlyphRenderPolicy::Synchronous` with `setGlyphRenderPolicy`. The default `Async` policy lets the rest of the scene draw while missing glyphs are prepared. [Frame integration](../cocos/base/Director.cpp) · [Label drawing](../cocos/2d/label/FontLabelDraw.cpp)

## Tune the shared glyph cache

The Director owns one `FontRendering` service. Workers rasterize glyphs on the CPU. On drawable frames the service collects completed images for upload to shared 2048 × 2048 atlas pages. Bitmap and SDF use single-channel pages (4 MiB each). MSDF uses RGBA8 pages (16 MiB each). [Glyph atlas](../cocos/2d/font/internal/GlyphAtlas.cpp)

| C++ configuration field | Default | What it controls |
| --- | --- | --- |
| `maxPages` | 4 | Total live pages and pages awaiting retirement, across all modes. |
| `glyphIdleTime` | 30 seconds | How long an unused glyph can stay cached before idle collection. Lua uses `glyphIdleTimeMs` in milliseconds. |
| `workerCount` | 4 | Number of raster workers. Change it when the queue and workers are idle. |
| `maxPendingGlyphs` | 4096 | Limit on outstanding glyph work. Visible glyphs have priority over prefetch. |
| `maxStagingBytes` | 32 MiB | Budget for packed glyph pixels awaiting upload. |
| `uploadBytesPerFrame` | 2 MiB | Budget for draining asynchronous results. The first glyph can exceed it so a large upload can make progress. |

In C++, edit the value from `getConfig()` and pass it to `configure`. In Lua, supply just the fields to change, for example `fonts:configure({ maxPages = 6 })`. Check for `Ready`. Invalid limits return `InvalidInput`. A change that conflicts with in-flight work or retiring pages can return `Busy`. Call `trim()` to evict entries that are free now. [Cache configuration and collection](../cocos/2d/font/FontRendering.cpp)

If glyphs are missing, inspect `getStats()`. Rising `capacityMisses` with `CacheFull` means the atlas could not make room. `TooLarge` can indicate a single glyph exceeds a page or the staging budget. Compare `queuedGlyphs`, `runningGlyphs` and `stagingBytes` with upload counts to distinguish a backlog from atlas pressure. C++ exposes cumulative encoded glyph and byte counts through `getUploadStats()`. Lua includes `uploadedGlyphs` and `uploadedBytes` in `fonts:getStats()`. [Cache and upload counters](../cocos/2d/font/FontRendering.h)

## Use SDF glyphs in a custom C++ renderer

Open font bytes with `cc::SdfFontSource::open(data, rasterPpem)`, choosing 32, 48 or 64 whole pixels per em. Check the returned pointer before use. On the engine thread, map code points with `glyphIndex`, read advances in font units and get SDF bounds in raster pixels. Call `prepare(requests, views)` with equally sized spans during an active frame before queue execution. Each drawable result supplies a texture and UV rectangle. Skip views with a null texture and keep each `view.lease` with its draw command so the atlas slot stays valid. [SDF font source API](../cocos/2d/font/SdfFontSource.h)
