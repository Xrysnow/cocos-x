#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace cc
{

/** Opaque ID of a registered native window. */
using TextInputWindowId = std::uint64_t;
/** Opaque ID of one editing activation. */
using TextInputSessionId = std::uint64_t;

/** Session validation, capability or activation result. */
enum class TextInputError
{
    none,
    invalidWindow,
    invalidArgument,
    invalidArea,
    invalidSnapshot,
    staleSnapshot,
    staleSession,
    unsupported,
    activationFailed,
};

/** Keyboard and input-method hint describing the text being edited. */
enum class TextInputPurpose { text, name, email, url, phone, number, decimal, password };
/** Requested automatic capitalization policy. */
enum class TextInputCapitalization { unspecified, none, sentences, words, characters };
/** Return-key action for the field. */
enum class TextInputAction { unspecified, done, search, send, next, go };
/** Coordinate system used for caret and line rectangles. */
enum class TextInputSpace { window, design };
/** Observation with an explicit unknown value. */
enum class TextInputKnowledge { unknown, no, yes };
/** Lifecycle of provisional composition text. */
enum class TextInputPreeditPhase { began, updated, ended };
/** Cause of the closed event. */
enum class TextInputCloseReason { requested, replaced, focusLost, activationFailed, nativeEnded };
/** Navigation, deletion, selection or return-key command for the editor. */
enum class TextInputCommandAction
{
    backspace,
    deleteForward,
    left,
    right,
    up,
    down,
    lineStart,
    lineEnd,
    selectAll,
    insertNewline,
    done,
    search,
    send,
    next,
    go,
    cancel,
};

/** Editor hints and opt-ins. Preedit observation and range editing also require backend support. */
struct TextInputOptions
{
    TextInputPurpose purpose = TextInputPurpose::text;
    TextInputCapitalization capitalization = TextInputCapitalization::unspecified;
    TextInputAction returnAction = TextInputAction::unspecified;
    bool multiline = false;
    std::optional<bool> autocorrect;
    bool observePreedit = false; ///< Request provisional composition updates separately from committed text.
    bool rangeEdit = false;      ///< Allow native replacement transactions against the editor's snapshot.
};

/** Rectangle in the coordinate system of the enclosing area. */
struct TextInputRect
{
    double x = 0;
    double y = 0;
    double width = 0;
    double height = 0;
};

/** Caret and line bounds with optional clipping for candidate placement. */
struct TextInputArea
{
    TextInputRect caret;
    TextInputRect line;
    std::optional<TextInputRect> clip;
    TextInputSpace space = TextInputSpace::window;
};

/** Directional selection in zero-based Unicode scalars, relative to the document or preedit as applicable. */
struct TextInputSelection
{
    std::size_t anchor = 0;
    std::size_t focus = 0;
};

/** Authoritative UTF-8 slice with origin, anchor and focus in absolute document scalar positions. */
struct TextInputSnapshot
{
    std::uint64_t revision = 0;
    std::size_t origin = 0;
    std::string utf8;
    std::size_t anchor = 0;
    std::size_t focus = 0;
    std::optional<std::uint64_t> acknowledgedTransaction; ///< Echo the applied edit's ID in the callback with revision = baseRevision + 1.
};

/** Optional caret geometry and surrounding text supplied at activation. */
struct TextInputInitialState
{
    std::optional<TextInputArea> area;
    std::optional<TextInputSnapshot> snapshot;
};

/** Native features negotiated for an editor session. */
struct TextInputCapabilities
{
    bool anchor = false;
    bool observePreedit = false;
    bool rangeEdit = false;
    bool reconversion = false;
    bool keyboardVisibility = false;
    bool keyboardOcclusion = false;
    bool requestKeyboard = false;
    bool cancelComposition = false;
};

/** Observed IME and keyboard state. An absent occlusion means unknown. */
struct TextInputState
{
    bool active = false;
    TextInputKnowledge composing = TextInputKnowledge::unknown;
    TextInputKnowledge imeOpen = TextInputKnowledge::unknown;
    TextInputKnowledge keyboardVisible = TextInputKnowledge::unknown;
    /** A zero-area rectangle represents a known absence of occlusion. */
    std::optional<TextInputRect> occlusion;
};

/** Identity of the focused editor and its native-control flag. */
struct TextInputFocus
{
    TextInputWindowId window = 0;
    TextInputSessionId session = 0;
    bool native = false;
    explicit operator bool() const { return session != 0; }
};

/** Committed UTF-8 to insert once at the current selection. */
struct TextInputCommit { std::string text; };

/** Replace the half-open absolute scalar range [start, end) with UTF-8 text. */
struct TextInputReplace
{
    std::size_t start = 0;
    std::size_t end = 0;
    std::string utf8;
};

/** Apply replacements in order to the base revision, set selectionAfter and acknowledge transactionId during the callback. */
struct TextInputEdit
{
    std::uint64_t baseRevision = 0;
    std::vector<TextInputReplace> operations;
    TextInputSelection selectionAfter;
    std::uint64_t transactionId = 0;
};

/** Provisional text and an optional selection relative to that text. */
struct TextInputPreedit
{
    std::string text;
    std::optional<TextInputSelection> selection;
    TextInputPreeditPhase phase = TextInputPreeditPhase::updated;
};

/** Editing action requested by the input method. */
struct TextInputCommand { TextInputCommandAction action; };
/** Observed state and optional target keyboard occlusion and animation duration in seconds. */
struct TextInputStateChanged
{
    TextInputState state;
    // A platform keyboard transition may announce its destination before the observed state changes.
    std::optional<TextInputRect> targetOcclusion;
    std::optional<double> animationDuration; ///< Keyboard transition time in seconds, if supplied.
};
/** Terminal notification for this session. */
struct TextInputClosed { TextInputCloseReason reason; };

/** The editing, observation or lifecycle event to dispatch. */
using TextInputPayload =
    std::variant<TextInputCommit, TextInputEdit, TextInputPreedit, TextInputCommand, TextInputStateChanged, TextInputClosed>;

/** An ordered event for the originating window and editing session. */
struct TextInputEvent
{
    TextInputWindowId window = 0;
    TextInputSessionId session = 0;
    std::uint64_t sequence = 0;
    TextInputPayload payload;
};

}  // namespace cc
