/****************************************************************************
Copyright (c) 2010      Ricardo Quesada
Copyright (c) 2010-2012 cocos2d-x.org
Copyright (c) 2013-2016 Chukong Technologies Inc.
Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.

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

#pragma once

#include "base/Ref.h"
#include "base/Value.h"

NS_CC_BEGIN

/**
 * Per-application preferences for the engine and game.
 *
 * Use on the engine thread. Configure application directories before the first
 * read or write. The first access loads PersistentData/configuration.json.
 * A directory that is not ready yet is retried on the next access.
 *
 * Only exact built-in names have engine defaults or validation rules. Other
 * UTF-8 keys are available to projects without registration, including keys
 * starting with "cocos.". Names are case-sensitive and dots are literal.
 *
 * Device creation reads cocos.gfx.desired_api and cocos.gfx.multithreaded.
 * Initial desktop fullscreen creation reads cocos.window.fullscreen_exclusive.
 * See document/configuration.md for all built-ins and their read points.
 * Query SystemInfo for build details and the active graphics device.
 */
class CC_DLL Configuration final : public Ref
{
public:
    /**
     * Get the engine-owned singleton without loading preferences or creating a file.
     * @return A borrowed pointer valid until engine shutdown or destroyInstance().
     */
    static Configuration* getInstance();

    /** Release the engine's reference during shutdown. Successful writes are already saved. */
    static void destroyInstance();

    /**
     * Read a preference without saving a default or fallback.
     * A saved choice can differ from the active device or window state.
     * Modifying a returned array or dictionary does not change the saved value.
     *
     * @param key Exact UTF-8 name of a built-in or application preference.
     * @param fallback Used only when both the override and built-in default are absent.
     * @return An independent copy of the override, built-in default or fallback, in that order.
     */
    Value getValue(std::string_view key, const Value& fallback = Value::Null) const;

    /**
     * Save one change synchronously. An identical override or removal of an
     * absent key succeeds without writing. Explicitly saving a default pins it.
     * Removing an override lets future defaults take effect.
     *
     * A successful change is immediately readable. Objects already initialized
     * keep their current settings until their own next read point.
     * Use one writer per profile and save when the user confirms a change.
     *
     * Values can contain booleans, finite numbers, UTF-8 strings, arrays and
     * string-keyed maps. Nest at most 64 containers. Null is only valid at
     * the top level to remove a key.
     *
     * @param key Exact UTF-8 name. Only built-ins have platform and range restrictions.
     * @param value New preference or Value::Null to remove the override.
     * @return True on success. Validation or I/O failure returns false and retains the previous preference.
     */
    bool setValue(std::string_view key, const Value& value);

    /** Return built-in preferences and defaults for diagnostics, excluding application keys. */
    std::string describeBuiltins() const;

private:
    Configuration() = default;
    ~Configuration() override = default;
    bool ensureLoaded() const;

    static Configuration* s_sharedConfiguration;
    enum class State { Pending, Ready, ReadOnly };
    mutable State _state = State::Pending;
    mutable ValueMap _values;
};

NS_CC_END
