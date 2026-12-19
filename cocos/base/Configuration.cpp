/****************************************************************************
Copyright (c) 2010      Ricardo Quesada
Copyright (c) 2010-2012 cocos2d-x.org
Copyright (c) 2013-2016 Chukong Technologies Inc.
Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
Copyright (c) 2020-2021 C4games Ltd

https://axmolengine.github.io/

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
****************************************************************************/

#include "base/Configuration.h"
#include "base/ConfigurationStorage.h"
#include "base/Log.h"
#include "gfx/backend/gfx-base/GFXDef-common.h"
#include <cmath>
#include <limits>
#include <utility>

NS_CC_BEGIN
#ifdef CC_GLFW_WAYLAND
namespace detail::configuration { bool requiresVulkan(); }
#endif

namespace
{
using API = gfx::API;
using Type = Value::Type;
namespace storage = detail::configuration;

enum class Rule { Boolean, Backend, Exclusive, Wgi, FrameRate, Projection, PixelFormat, Quality, Lights };

#if CC_TARGET_PLATFORM == CC_PLATFORM_MAC || CC_TARGET_PLATFORM == CC_PLATFORM_IOS
constexpr API defaultBackend = API::METAL;
#else
constexpr API defaultBackend = API::VULKAN;
#endif

struct Option
{
    const char* key;
    Value initial;
    Rule rule = Rule::Boolean;
};

const auto& options()
{
    static const Option entries[] = {
        {"cocos.gfx.desired_api", Value(static_cast<int>(defaultBackend)), Rule::Backend},
        {"cocos.gfx.multithreaded", Value(true), Rule::Boolean},
        {"cocos.window.fullscreen_exclusive", Value(), Rule::Exclusive},
        {"cocos.gamepad.windows.wgi", Value(false), Rule::Wgi},
        {"cocos.fps", Value(60.0), Rule::FrameRate},
        {"cocos.display_fps", Value(false)},
        {"cocos.render.projection", Value("3d"), Rule::Projection},
        {"cocos.texture.pixel_format_for_png", Value("rgba8888"), Rule::PixelFormat},
        {"cocos.texture.pvrv2_has_alpha_premultiplied", Value(false)},
        {"cocos.texture.astc_has_pma", Value(true)},
        {"cocos.texture.etc2_has_pma", Value(false)},
        {"cocos.3d.animate_quality", Value(1), Rule::Quality},
        {"cocos.3d.max_dir_light_in_shader", Value(1), Rule::Lights},
        {"cocos.3d.max_point_light_in_shader", Value(1), Rule::Lights},
        {"cocos.3d.max_spot_light_in_shader", Value(1), Rule::Lights}
    };
    return entries;
}

const Option* findOption(std::string_view key)
{
    for (const auto& option : options())
        if (key == option.key)
            return &option;
    return nullptr;
}

bool valid(const Option& option, const Value& value)
{
    const auto type = value.getTypeFamily();
    switch (option.rule)
    {
    case Rule::Boolean:
    case Rule::Exclusive:
    case Rule::Wgi:
        return type == Type::BOOLEAN;
    case Rule::Projection:
    case Rule::PixelFormat:
    {
        if (type != Type::STRING)
            return false;
        const auto text = value.asStringRef();
        if (option.rule == Rule::Projection)
            return text == "2d" || text == "3d" || text == "custom";
        return text == "rgba8888" || text == "rgba4444" || text == "rgba5551";
    }
    default:
        break;
    }

    if (type != Type::INTEGER && type != Type::FLOAT && type != Type::DOUBLE)
        return false;
    const auto n = value.asDouble();
    if (!std::isfinite(n))
        return false;
    if (option.rule == Rule::FrameRate)
    {
        if (!(n > 0 && n <= std::numeric_limits<float>::max()))
            return false;
        const auto fps = static_cast<float>(n);
        return fps > 0 && std::isfinite(1.0f / fps) && 1.0f / fps > 0;
    }
    if (std::trunc(n) != n)
        return false;
    if (option.rule == Rule::Backend)
        return n >= static_cast<int>(API::GLES2) && n <= static_cast<int>(API::VULKAN);
    return n >= 0 && n <= (option.rule == Rule::Quality ? 2 : 4);
}

// Validate against the active window system only on writes. A different host
// may still use a preference which is unavailable on the current one.
bool writable(Rule rule, const Value& value)
{
    if (rule == Rule::Wgi)
        return CC_TARGET_PLATFORM == CC_PLATFORM_WIN32;
    if (rule == Rule::Exclusive)
        return CC_TARGET_PLATFORM == CC_PLATFORM_WIN32 || CC_TARGET_PLATFORM == CC_PLATFORM_LINUX ||
               CC_TARGET_PLATFORM == CC_PLATFORM_MAC;
    if (rule != Rule::Backend)
        return true;
    const auto api = static_cast<API>(value.asInt());
#if CC_TARGET_PLATFORM == CC_PLATFORM_IOS
    return false;
#elif CC_TARGET_PLATFORM == CC_PLATFORM_MAC
    return api == API::METAL;
#elif CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID
    return api == API::GLES3 || api == API::VULKAN;
#else
    if (api == API::VULKAN)
        return true;
#ifdef CC_GLFW_WAYLAND
    if (detail::configuration::requiresVulkan())
        return false;
#endif
    return api == API::GLES2 || api == API::GLES3;
#endif
}
} // namespace

Configuration* Configuration::s_sharedConfiguration = nullptr;

Configuration* Configuration::getInstance()
{
    if (!s_sharedConfiguration)
        s_sharedConfiguration = cc::IntrusivePtr{new Configuration()}.detach();
    return s_sharedConfiguration;
}

void Configuration::destroyInstance()
{
    CC_SAFE_RELEASE_NULL(s_sharedConfiguration);
}

bool Configuration::ensureLoaded() const
{
    if (_state != State::Pending)
        return _state == State::Ready;

    ValueMap values;
    const auto result = storage::load(values);
    if (result == storage::LoadResult::Retry)
        return false;
    if (result == storage::LoadResult::Failed)
    {
        CC_LOG_WARNING("Cannot load configuration.json, using defaults without overwriting the file");
        _state = State::ReadOnly;
        return false;
    }

    for (const auto& option : options())
    {
        const auto it = values.find(option.key);
        if (it != values.end() && !valid(option, it->second))
        {
            CC_LOG_WARNING("Ignoring invalid configuration value for %s", option.key);
            values.erase(it);
        }
    }
    _values.swap(values);
    _state = State::Ready;
    return true;
}

Value Configuration::getValue(std::string_view key, const Value& fallback) const
{
    ensureLoaded();
    if (const auto it = _values.find(key); it != _values.end())
        return it->second;
    if (const auto* option = findOption(key); option && !option->initial.isNull())
        return option->initial;
    return fallback;
}

bool Configuration::setValue(std::string_view key, const Value& value)
{
    if (!ensureLoaded())
    {
        CC_LOG_WARNING("Configuration unavailable or read-only");
        return false;
    }
    if (const auto* option = findOption(key); option && !value.isNull() &&
        (!valid(*option, value) || !writable(option->rule, value)))
    {
        CC_LOG_WARNING("Invalid or unsupported configuration value for %s", option->key);
        return false;
    }

    const auto it = _values.find(key);
    if (value.isNull() ? it == _values.end() : (it != _values.end() && storage::equal(it->second, value)))
        return true;

    ValueMap candidate = _values;
    if (value.isNull())
        candidate.erase(std::string(key));
    else
        hlookup::set_item(candidate, key, value);
    if (!storage::save(candidate))
    {
        CC_LOG_WARNING("Failed to serialize or replace configuration.json, keeping previous settings");
        return false;
    }
    _values.swap(candidate);
    return true;
}

std::string Configuration::describeBuiltins() const
{
    ValueMap result;
    for (const auto& option : options())
        result[option.key] = getValue(option.key);
    return Value(std::move(result)).getDescription();
}

NS_CC_END
