#pragma once

#include "platform/PlatformDefine.h"
#include "platform/TextInputTypes.h"

#include <chrono>
#include <functional>
#include <memory>

namespace cc
{

class TextInputBackend;
class TextInputEventSink;
namespace text_input_detail
{
struct Router;
}

/** Return the stable name used in scripts and logs. */
CC_DLL const char* textInputErrorName(TextInputError error);

/** Move-only editing session. Use and release it on the engine thread. Destruction initiates closure. */
class CC_DLL TextInputSession
{
public:
    TextInputSession() = default;
    ~TextInputSession();
    TextInputSession(TextInputSession&& other) noexcept;
    TextInputSession& operator=(TextInputSession&& other) noexcept;

    TextInputSession(const TextInputSession&) = delete;
    TextInputSession& operator=(const TextInputSession&) = delete;

    /** Check whether this session is open. */
    explicit operator bool() const;
    /** Read the registered window identity for this session. */
    TextInputWindowId window() const { return _window; }
    /** Read the session identity attached to queued events. */
    TextInputSessionId id() const { return _id; }

    /** Publish caret, line and clipping rectangles for candidate placement. An empty area clears the anchor. */
    TextInputError setArea(std::optional<TextInputArea> area);
    /** Publish authoritative surrounding text and selection. Acknowledge a range edit during its callback. */
    TextInputError updateState(TextInputSnapshot snapshot);
    /** Read the capabilities negotiated for this session. */
    TextInputCapabilities capabilities() const;
    /** Read observed composition, keyboard visibility and occlusion. */
    TextInputState state() const;
    /** Ask the backend to show or hide the software keyboard if supported. */
    TextInputError requestKeyboard(bool visible);
    /** Discard the current preedit if supported, keeping the field open. */
    TextInputError cancelComposition();
    /** Initiate closure of this editing session. */
    TextInputError close();

private:
    friend class TextInputService;
    TextInputSession(const std::shared_ptr<text_input_detail::Router>& router,
                     TextInputWindowId window,
                     TextInputSessionId id);
    void release();

    std::weak_ptr<text_input_detail::Router> _router;
    TextInputWindowId _window = 0;
    TextInputSessionId _id = 0;
    bool _closed = false;
};

/** Session acquired by begin(), or the validation or activation error. */
struct TextInputBeginResult
{
    TextInputSession session;
    TextInputError error = TextInputError::none;
    explicit operator bool() const { return error == TextInputError::none; }
};

/** Per-view input router. Use it on the engine thread except for the thread-safe focus queries. */
class CC_DLL TextInputService
{
public:
    using Callback = std::function<void(const TextInputEvent&)>;
    using FocusChangedCallback = std::function<void(TextInputFocus)>;
    using CoordinateTransform = std::function<std::optional<TextInputArea>(const TextInputArea&)>;

    TextInputService();
    ~TextInputService();
    TextInputService(const TextInputService&) = delete;
    TextInputService& operator=(const TextInputService&) = delete;

    /** Activate a custom editor in a focused window. Retain the returned session while its callback can access the editor. */
    TextInputBeginResult begin(TextInputWindowId window,
                               TextInputOptions options,
                               Callback onEvent,
                               TextInputInitialState initial = {});
    /** Reserve text focus for a native control which delivers edits through its own delegate. */
    TextInputBeginResult beginNativeEditing(TextInputWindowId window,
                                            Callback onEvent,
                                            TextInputCapabilities capabilities = {});

    /** Attach a backend and optional coordinate transform. Keep the native window alive through unregisterWindow(). */
    TextInputWindowId registerWindow(std::unique_ptr<TextInputBackend> backend,
                                      bool focused,
                                      CoordinateTransform transform = {});
    /** Detach the backend before destroying its native window. */
    void unregisterWindow(TextInputWindowId window);
    /** Forward window focus changes. Focus loss closes the active editor. */
    void setWindowFocused(TextInputWindowId window, bool focused);
    /** Reapply the candidate anchor after changes to window geometry or transform. */
    void geometryChanged(TextInputWindowId window);
    /** Drop editor callbacks and close outstanding sessions. */
    void reset();

    /** Capture a destination for this window's current session. Set includeNative to include native controls. */
    TextInputEventSink sinkForWindow(TextInputWindowId window, bool includeNative = false) const;
    /** Check whether an editor currently holds text focus. */
    bool hasTextFocus() const;
    /** Read the focused window, session and native-control flag. */
    TextInputFocus focus() const;
    /** Replace the callback notified when text focus changes. */
    void setFocusChangedCallback(FocusChangedCallback callback);

    /** Deliver whole queued events within the event count and elapsed-time budgets. A callback may close its own session. */
    std::size_t dispatchPending(std::size_t maxEvents = 128,
                                std::chrono::microseconds budget = std::chrono::milliseconds(2));

private:
    TextInputBeginResult beginEditing(TextInputWindowId window,
                                      TextInputOptions options,
                                      Callback onEvent,
                                      TextInputInitialState initial,
                                      std::optional<TextInputCapabilities> nativeCapabilities);

    std::shared_ptr<text_input_detail::Router> _router;
};

}  // namespace cc
