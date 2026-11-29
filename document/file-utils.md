# File utilities and resource lookup

Use `cc::FileUtils` in C++ or `cc.FileUtils` in Lua to locate game resources and manage files on disk. A logical name such as `ui/menu.json` can resolve to a loose file, an Android package asset, or an entry in a mounted ZIP. Keep the returned `FileHit` when the choice of source matters. For saves and caches, choose a physical application directory. [FileUtils API](../cocos/platform/FileUtils.h)

## Read related resources in Lua

Suppose two themes each contain `ui/menu.json` and `ui/icons.png`. Find the menu once, then look for the image relative to that menu. This keeps the pair together even if the other theme has higher priority when the image is loaded.

```lua
local files = cc.FileUtils:getInstance()

local function readMenu()
    local menu, err = files:findFile("ui/menu.json")
    if not menu then return nil, err end

    local icons, lookupError = files:findSibling(menu, "icons.png")
    if not icons then return nil, lookupError end

    local json, readError = files:readFile(menu)
    if not json then return nil, readError end
    local png, imageError = files:readFile(icons)
    if not png then return nil, imageError end
    return { json = json, png = png }
end
```

`readFile(hit)` returns a binary-safe Lua string, including an empty string for an empty file. Lookup and read failures return `nil, error` with numeric `code`, `domain` and `nativeCode` fields. Inspect `hit.name`, `hit.root` and `hit.entryKey` to diagnose which mount and entry won. Pass `hit.nativePath` to a path-only library only when that field is present. [Lua file lookup bindings](../cocos/scripting/lua-bindings/manual/base/cclua_file_read.cpp)

## Control which copy wins

A **read adapter** tells `FileUtils` how to find and open entries in one source. A **mount** is a registration of an adapter under a name, numeric ID and priority. For example, two ZIPs can both have kind `zip` while their mount names are `winter` and `base`. The lookup has two levels. Priority orders the mounts (newest registration first on a tie), then each built-in adapter tries its own roots in order. [Read adapter interface](../cocos/platform/FileReadAdapter.h) · [Lookup implementation](../cocos/platform/FileReadRegistry.cpp)

Suppose a desktop game mounts a ZIP named `winter` at priority `0` with roots `hd/` and `common/`. The built-in `physical` mount has its default priority of `-20` and one root, the game's resources directory. A request for `ui/menu.json` searches the ZIP first.

| Order | Candidate | Example outcome |
| --- | --- | --- |
| 1 | `hd/ui/menu.json` inside the ZIP | Missing. Continue within the same ZIP. |
| 2 | `common/ui/menu.json` inside the ZIP | Found. `findFile` returns this hit immediately. |
| 3 | `ui/menu.json` under the physical root | Also present. `findAllFiles` includes this second hit. |

Prepending a root to the physical mount changes only step 3. Raising the physical mount's priority above zero moves its entire search ahead of both ZIP roots. Opening the hit from step 2 calls the original ZIP adapter with the key `common/ui/menu.json`. If opening that entry fails, the caller receives the error. Choosing a fallback after an open or decode failure is a separate decision.

| Operation | When to use it |
| --- | --- |
| `findFile(name)` | Select the first matching file in lookup order. |
| `findAllFiles(name)` | Inspect all matches in order, for example to diagnose a shadowed theme. A successful search with no matches gives an empty collection. |
| `findFileIn(id, name)` | Limit lookup to one registered adapter. Lua adapter IDs are decimal strings. |
| `findPlatformFile(name)` | Limit lookup to the built-in physical and Android package sources. |
| `findSibling(hit, relativeName)` | Resolve a companion file through the original adapter. A missing companion fails the lookup. |

Use `setSearchPaths` to replace the platform search list or `addSearchPath(path, true)` to try a root first within its adapter. Relative platform roots use the default resource root. `getOriginalSearchPaths()` returns the configured list and `getSearchPaths()` shows the effective platform paths. For a mounted pack, use its ID with `setAdapterSearchPaths` or `addAdapterSearchPath`. Inspect `getReadAdapters()` for the current order, IDs and per-adapter roots.

`fullPathForFilename` supports callers that use strings. It passes an absolute input through, even if the file is missing. A ZIP hit can yield the original logical name, and an Android package hit uses an `assets/` name. Use `isFileExist` to test availability or `findFile` to retain a specific match. A hit keeps the adapter and its roots alive across reprioritization, replacement and removal. A physical file can still change on disk before it is opened. [Read adapter and hit types](../cocos/platform/FileReadAdapter.h)

### Follow a name through the built-in adapters

| Adapter kind | Names it receives | How it identifies and opens a file |
| --- | --- | --- |
| `physical` | Logical names under its roots and native absolute paths. Absolute paths bypass the roots. | Probes for a regular file. The entry key is the canonical filesystem path, and `nativePath` holds the absolute name used to reopen it. |
| `zip` | Logical names under roots inside one archive. An empty-string root exposes the top of the archive. | Looks up the normalized archive entry key in its index. Opening that key yields a seekable reader for the entry. |
| `android-package` | Logical names under the package roots, plus explicit `assets/…` names on Android. The explicit form strips the prefix and bypasses the roots. | For each candidate, probes the expansion archive (OBB) when mounted, then the APK assets. The `obb:` or `apk:` entry key preserves the source for open and sibling lookup. Its default priority is `-10`. |

Path routing applies even to `findFileIn`. Passing a native absolute filename with a ZIP mount ID yields no hit. On Android, use a logical name to allow a ZIP override and an explicit `assets/` name to request the package copy. Use the directory APIs for names ending in `/`. [Registry routing](../cocos/platform/FileReadRegistry.cpp) · [Physical adapter](../cocos/platform/PhysicalReadAdapter.cpp) · [Android package adapter](../cocos/platform/android/AndroidPackageReadAdapter.cpp)

### Inspect a shadowed resource in Lua

Print the live lookup order and every hit for the same logical name. The first list includes mounts that supplied no match. The second shows the entries that actually exist.

```lua
local files = cc.FileUtils:getInstance()
for _, mount in ipairs(files:getReadAdapters()) do
    print(mount.id, mount.name, mount.priority, table.concat(mount.roots, ", "))
end

local hits, err = files:findAllFiles("ui/menu.json")
if not hits then
    print("Lookup failed", err.code, err.domain, err.nativeCode)
else
    for rank, hit in ipairs(hits) do
        print(rank, hit.name, hit.kind, hit.root, hit.entryKey, hit.nativePath)
    end
end
```

Each hit records the mount ID, name and priority at lookup time. `root` identifies the search root when one was used, `entryKey` identifies the entry within its adapter, and `source` describes its origin. The registry suppresses repeated keys within a single mount during a lookup. Two mounts can therefore report the same key. In Lua, keep `hit.adapterId` as a decimal string for calls such as `files:findFileIn(hit.adapterId, name)`. That call performs a fresh search using the mount's current roots. Pass the original hit to `readFile` to reopen the recorded entry. [Hit fields and Lua bindings](../cocos/scripting/lua-bindings/manual/base/cclua_file_read.cpp)

## Mount a ZIP theme in C++

For a ZIP containing `theme/ui/menu.json`, expose `theme/` as a root so callers can request `ui/menu.json`. Priority zero places this pack ahead of the default platform sources.

```cpp
#include "io/zip/ZipReadAdapter.h"
#include "platform/FileUtils.h"

cc::io::Result<cc::AdapterId> mountTheme(std::string_view nativeZipPath)
{
    using Result = cc::io::Result<cc::AdapterId>;
    auto reader = cc::archive::ZipReader::openFile(nativeZipPath);
    if (!reader) return Result::failure(reader.error);

    auto adapter = cc::ZipReadAdapter::create(reader.value, {"theme/"});
    if (!adapter) return Result::failure(adapter.error);

    return cc::FileUtils::getInstance()->registerReadAdapter("theme", adapter.value, 0.0f);
}
```

Keep the returned ID. `setAdapterPriority(id, priority)` and `setAdapterSearchPaths(id, roots)` preserve it. To switch packs under the same name, call `replaceReadAdapter(id, name, adapter, priority)` and keep the new ID on success. A failed replacement leaves the old mount in place. Names must be nonempty, unique and free of embedded NULs, and priorities must be finite. Call `unregisterReadAdapter(id)` to remove a pack from future lookups. Existing hits can still open entries through the old adapter. The Lua `FileUtils` bindings expose queries and priority/root changes. Registration, replacement and removal are C++ operations. [Adapter registry](../cocos/platform/FileReadRegistry.cpp) · [Lua bindings](../cocos/scripting/lua-bindings/manual/base/cclua_file_read.cpp)

ZIP lookup consults the archive index. Decompression can happen later, when a caller opens the hit. If the archive reader cannot seek directly, it materializes the entry in memory up to `entry.maxMemoryBytes`, or in a temporary file for larger entries within `entry.maxBytes`. For repeated reads of a small asset, the C++ owner can call `adapter->readBytes("theme/ui/menu.json")` with the **archive entry key**, including the root. This populates the adapter's byte cache. Later opens reuse those bytes with independent cursors. `maxCacheBytes` limits the shared cache, and `removeCached(key)` or `clearCache()` releases cached entries. [ZIP adapter](../cocos/io/zip/ZipReadAdapter.cpp) · [Seekable ZIP entries](../cocos/io/zip/ZipReader.cpp)

## Choose a read API

| C++ operation | Result |
| --- | --- |
| `getStringFromFile(name)`, `getDataFromFile(name)` | Whole-file text or bytes. A missing file and an empty file can both produce an empty result. |
| `getContents(name, &buffer)`, `getContents(hit, &buffer)` | Fills a `std::string`, byte vector or `cc::Data`. Check for `FileUtils::Status::OK` before consuming it. The whole-file limit is `UINT32_MAX` bytes. |
| `openRead(hit)` | Returns a result containing an owned `cc::FileStream` for reading in chunks. Each open has its own cursor. |
| `getFileSize(name)`, `fileSize(hit)` | The name-based call returns a byte count or `-1`. The hit-based call returns a size hint when available, otherwise it opens the entry to obtain the size. |
| `getValueMapFromFile(name)`, `getValueVectorFromFile(name)` | Read a plist dictionary or array. Use `getValueMapFromHit(hit)` for a dictionary from a particular source. |

The C++ callback overloads of `getStringFromFile` and `getDataFromFile` select the hit at submission, read on the I/O worker and deliver the result through the scheduler on the cocos thread. Keep callback-owned state alive until delivery. [File operations](../cocos/platform/FileUtils.cpp)

For a parser that needs the entire input, `getContents(hit, &buffer)` opens the recorded entry, asks the stream for its length, reads exactly that many bytes and checks for EOF and a successful close. An empty entry can complete with `OK`. A missing logical name produces `NotExists` in the name-based overload. An entry that can no longer be opened produces `OpenFailed`. An unknown size produces `ObtainSizeFailed`, an oversized file produces `TooLarge`, and an early EOF, extra trailing byte or failed close produces `ReadFailed`. Consume the buffer only after `OK`. With `openRead(hit)`, the caller controls the read size and can inspect the original adapter error if opening fails. [Whole-file reader](../cocos/platform/FileUtils.cpp)

## Implement a read adapter in C++

This adapter exposes a single embedded `ui/default.json` as a fallback at priority `-30`. Loose files and Android package assets at their default priorities can override it. A lookup only emits the entry description. Opening the hit creates a fresh cursor over the embedded string, whose storage lasts for the life of the process.

```cpp
#include "io/core/MemoryStream.h"
#include "platform/FileUtils.h"

class EmbeddedDefaults final : public cc::FileReadAdapter
{
public:
    std::string_view kind() const noexcept override { return "embedded"; }
    std::span<const std::string> searchPaths() const override { return {}; }

    cc::io::Result<cc::AdapterPtr> withSearchPaths(const std::vector<std::string>&) const override
    {
        return cc::io::Result<cc::AdapterPtr>::failure({cc::io::ErrorCode::NotSupported});
    }

    cc::io::Status visitFiles(cc::ReadQuery query, const cc::HitVisitor& emit) const override
    {
        if (query.kind == cc::PathKind::Logical && query.name == key)
            emit({std::nullopt, std::string(key), "embedded defaults", std::nullopt,
                  static_cast<int64_t>(contents.size())});
        return cc::io::Status::success();
    }

    cc::io::Result<cc::ReadFile> openEntry(const cc::AdapterEntry& entry) const override
    {
        using Result = cc::io::Result<cc::ReadFile>;
        if (entry.entryKey != key) return Result::failure({cc::io::ErrorCode::NotFound});
        auto stream = cc::io::MemoryStream::borrow(contents.data(), contents.size());
        if (!stream) return Result::failure(stream.error);
        return cc::readFileFromStream(std::move(stream.value));
    }

private:
    static constexpr std::string_view key = "ui/default.json";
    static constexpr std::string_view contents = R"({"scale":1})";
};

cc::io::Result<cc::AdapterId> mountDefaults()
{
    return cc::FileUtils::getInstance()->registerReadAdapter(
        "defaults", std::make_shared<EmbeddedDefaults>(), -30.0f);
}
```

For an adapter serving multiple entries or configurable roots, the following contracts govern lookup, reopening and relative references. [Adapter interface](../cocos/platform/FileReadAdapter.h) · [Stream bridge](../cocos/platform/FileReadAdapter.cpp)

| Method | Contract |
| --- | --- |
| `kind()`, `searchPaths()` | Return views backed by storage that lives with the adapter. A rootless source can expose an empty span, as above. |
| `withSearchPaths(roots)` | Validate the roots and return an adapter with the new ordered list. Keep the old instance usable by outstanding hits. Immutable indexes and file data can be shared. |
| `visitFiles(query, emit)` | Emit matches in search order. After `Visit::Stop`, return immediately. An ordinary miss succeeds with zero emissions so the registry can try the next mount. A failed status aborts the search. Use a stable entry key and supply a zero-based `rootIndex` only when a listed root produced the hit. An out-of-range index produces `InvalidBackend`. |
| `openEntry(entry)` | Reopen the emitted key and return an owned reader with its own cursor. `readFileFromStream` bridges a readable, seekable `io::Stream`. Implement size and position queries for whole-file and Lua readers. Lookup and opening can run on different threads, so synchronize mutable state such as caches. |
| `findSibling(parent, name)` | Resolve the relative name from the parent entry's directory in its original source. The default returns `NotSupported`. Implement this when resources reference companions, such as a descriptor and its texture. |

## Write application data

Choose `AppDirectory::PersistentData` for saves and settings, or `AppDirectory::TransientData` for content the application can regenerate after eviction. `queryAppDirectory` resolves a root. `ensureAppDirectory` creates and verifies the root or a relative subdirectory. A successful result contains an absolute UTF-8 path with a trailing slash. Check `status` before appending the filename.

```cpp
#include "io/core/FileStream.h"
#include "platform/FileUtils.h"

bool writeThumbnail(std::string_view pngBytes)
{
    auto* files = cc::FileUtils::getInstance();
    auto dir = files->ensureAppDirectory(cc::AppDirectory::TransientData, "thumbnails");
    if (dir.status != cc::DirectoryStatus::Ok) return false;

    cc::io::FileOpenOptions options;
    options.access = cc::io::FileAccess::Write;
    options.creation = cc::io::FileCreation::CreateAlways;
    auto file = cc::io::FileStream::open(dir.path + "preview.png", options);
    if (!file) return false;

    auto written = file.value->writeAll(pngBytes.data(), pngBytes.size());
    auto closed = file.value->close();
    return written && closed;
}
```

The example replaces a regenerable thumbnail and checks both the write and close results. For nonempty strings or `cc::Data`, `writeStringToFile` and `writeDataToFile` are convenience calls. Their shared implementation reports success once the output stream opens. Use an explicit stream when the caller needs to detect a short write or a close error. [FileUtils write helpers](../cocos/platform/FileUtils.cpp) · [Byte streams](../cocos/io/core/README.md)

| Platform | Default persistent root | Default transient root |
| --- | --- | --- |
| Windows | LocalAppData/`<appId>/data/` | LocalAppData/`<appId>/cache/` |
| Linux | `$XDG_DATA_HOME/<appId>/` (fallback `~/.local/share/<appId>/`) | `$XDG_CACHE_HOME/<appId>/` (fallback `~/.cache/<appId>/`) |
| macOS and iOS | User Application Support/`<appId>/data/` | User Caches/`<appId>/` |
| Android | Application context's `getFilesDir()` | Application context's `getCacheDir()` |

If the host supplies an app ID or absolute root overrides, call `FileUtils::configureAppDirectories` before the first valid query or ensure. That first call to query or ensure freezes the configuration for both roots, even if resolution fails. On directory errors, inspect `DirectoryResult::status`, `nativeDomain` and `nativeCode`. [Directory configuration](../cocos/platform/AppDirectories.h) · [Platform defaults](../cocos/platform/AppDirectories.cpp) · [Apple defaults](../cocos/platform/apple/AppDirectories-apple.mm)

`getWritablePath()` and `getNativeWritableAbsolutePath()` expose the separately configurable writable directory. Check for an empty string before joining a path. `setWritablePath` resolves a relative override against the current working directory at the time of the call. The setter accepts a location without creating it or checking write access.

## List and manage directories

Use `listFiles(dir)` for immediate children and the C++ `listFilesRecursively(dir, &paths)` to append descendants to a vector. Native listings include files and directories, with a trailing slash on directory names. Android also supports immediate listings of package assets. To enumerate the entries of a mounted ZIP, use its `ZipReader::entries()`. [Directory operations](../cocos/platform/FileUtils.cpp) · [ZIP reader](../cocos/io/zip/ZipReader.h)

Use physical destination paths for `createDirectory`, `renameFile`, `removeFile` and `removeDirectory`. The last operation removes a directory and its contents recursively. For user-selected files or folders that require a platform access grant, use the document handle supplied by the picker. [Native file dialogs and document access](native-file-dialogs.md)
