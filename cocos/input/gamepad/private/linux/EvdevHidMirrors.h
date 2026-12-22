#pragma once

#include <sys/stat.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>

namespace cc::input::detail {

// hidraw can report HUP while the same HID instance's event nodes still open
// and answer ioctls. Recheck only its mirrors after teardown has settled.
class EvdevHidMirrors {
public:
    static constexpr std::uint64_t fallbackDelayNs = 120'000'000;

    void attach(const std::string& parent)
    {
        auto& entry = _parents[parent];
        ++entry.owners;
        entry.retryAt = 0;
    }

    void detach(const std::string& parent, std::uint64_t now)
    {
        const auto found = _parents.find(parent);
        if (found != _parents.end() && found->second.owners && --found->second.owners == 0)
            found->second.retryAt = now + fallbackDelayNs;
    }

    std::uint64_t nextScan(std::uint64_t regularScan) const
    {
        for (const auto& [parent, entry] : _parents)
            if (entry.retryAt)
                regularScan = std::min(regularScan, entry.retryAt);
        return regularScan;
    }

    void expire(std::uint64_t now)
    {
        std::erase_if(_parents, [now](const auto& item) {
            return item.second.retryAt && item.second.retryAt <= now;
        });
    }

    bool empty() const { return _parents.empty(); }

    bool hidden(std::string_view node, const struct stat& file)
    {
        for (auto& [parent, entry] : _parents)
        {
            if (!node.empty())
            {
                if (!node.starts_with(parent) || (node.size() != parent.size() && node[parent.size()] != '/'))
                    continue;
                entry.files[file.st_rdev] = file.st_ino;
                return true;
            }
            // The sysfs link may vanish before /dev/input/eventN. A reused
            // event number alone cannot identify the old file.
            const auto found = entry.files.find(file.st_rdev);
            if (found != entry.files.end() && found->second == file.st_ino)
                return true;
        }
        return false;
    }

private:
    struct Entry {
        unsigned owners = 0;
        std::uint64_t retryAt = 0;
        std::map<dev_t, ino_t> files;
    };
    std::map<std::string, Entry> _parents;
};

} // namespace cc::input::detail
