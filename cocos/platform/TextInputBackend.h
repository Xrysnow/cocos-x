#pragma once

#include "platform/PlatformDefine.h"
#include "platform/TextInputTypes.h"

#include <memory>

namespace cc
{

class TextInputService;
namespace text_input_detail
{
struct Channel;
struct Router;
}

/** Capture this session-bound destination when queuing native work. Its posting methods are safe on a platform UI thread. */
class CC_DLL TextInputEventSink
{
public:
    TextInputEventSink() = default;
    /** Test whether the captured event channel is still available. */
    explicit operator bool() const;
    /** Return the activation's registered window ID. */
    TextInputWindowId window() const { return _window; }
    /** Return the activation's session ID. */
    TextInputSessionId session() const { return _session; }

    /** Capture the epoch alongside the snapshot used to calculate an asynchronous range edit. */
    std::uint64_t snapshotEpoch() const;
    /** Queue an event for the captured session. Supply the captured snapshot epoch for asynchronous range edits. */
    bool post(TextInputPayload payload, std::uint64_t snapshotEpoch = 0) const;
    /** Post terminal closure after any final events for the activation. */
    bool closed(TextInputCloseReason reason = TextInputCloseReason::requested) const;

private:
    friend class TextInputService;
    friend struct text_input_detail::Router;
    explicit TextInputEventSink(const std::shared_ptr<text_input_detail::Channel>& channel);

    std::weak_ptr<text_input_detail::Channel> _channel;
    TextInputWindowId _window = 0;
    TextInputSessionId _session = 0;
};

/** Options, initial editor state and event destination supplied to a newly activated backend. */
struct TextInputActivation
{
    TextInputEventSink sink;
    TextInputOptions options;
    TextInputInitialState initial;
};

/** Native editor adapter owned by a registered window. Release native hooks on destruction. */
class CC_DLL TextInputBackend
{
public:
    virtual ~TextInputBackend() = default;
    /** Report features supported for custom editors on this window. */
    virtual TextInputCapabilities capabilities() const = 0;
    /** Report capabilities offered while a native control owns text focus. */
    virtual TextInputCapabilities nativeEditingCapabilities() const { return {}; }
    /** Start the native input context for this activation and retain its sink for asynchronous messages. */
    virtual TextInputError activate(const TextInputActivation& activation) = 0;
    /** Apply a window-space candidate anchor or clear it when absent. */
    virtual void setArea(const std::optional<TextInputArea>& area) = 0;
    /** Update candidate placement after a view change using the newly transformed area. */
    virtual void geometryChanged(const std::optional<TextInputArea>& area) { setArea(area); }
    /** Replace the surrounding text and selection visible to the input method. */
    virtual void updateSnapshot(const TextInputSnapshot& snapshot) = 0;
    /** Request keyboard visibility and report unsupported operations. */
    virtual TextInputError requestKeyboard(bool visible) = 0;
    /** Cancel the current composition while retaining the editing context. */
    virtual TextInputError cancelComposition() = 0;

    /** Stop accepting edits, post final messages and close the activation's sink. Shutdown may complete asynchronously. */
    virtual void deactivate() = 0;
};

}  // namespace cc
