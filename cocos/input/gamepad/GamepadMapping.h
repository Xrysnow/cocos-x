#pragma once

#include "input/gamepad/GamepadTypes.h"

#include <cstddef>
#include <string>
#include <vector>

namespace cc::input {

/** Origin of a mapping, used to resolve precedence between matching entries. */
enum class MappingSource { BuiltIn, Application, User };
/** Outcome of adding one mapping, including shadowing and platform-condition skips. */
enum class MappingChange {
    Added,            ///< A new mapping was stored.
    Replaced,         ///< The previous mapping was replaced.
    Unchanged,        ///< The mapping already applies or no change was needed.
    Shadowed,         ///< A higher-priority source takes precedence.
    ConditionSkipped, ///< The entry's platform or other condition did not match.
    Error             ///< See the diagnostics for the rejected entry.
};

/** Line, column, machine-readable code and detail for a mapping observation. */
struct Diagnostic {
    std::size_t line = 0;
    std::size_t column = 0;
    std::string code;
    std::string message;
};

/** Source and unavailable bindings for the mapping selected in a published frame. */
struct MappingDetails {
    std::optional<MappingSource> source;
    std::vector<Diagnostic> diagnostics;
};

/** Outcome and diagnostics for a single mapping. */
struct MappingResult {
    MappingChange change = MappingChange::Error;
    std::vector<Diagnostic> diagnostics;

    /** Return 1 for an addition, -1 for an error, and 0 for other outcomes. */
    constexpr int sdlCode() const noexcept {
        switch (change) {
        case MappingChange::Added: return 1;
        case MappingChange::Error: return -1;
        default: return 0;
        }
    }
};

/** Counts and diagnostics for a batch, with a separate error for a failed batch operation. */
struct ImportReport {
    unsigned added = 0;
    unsigned replaced = 0;
    unsigned unchanged = 0;
    unsigned skipped = 0;
    unsigned failed = 0;
    std::vector<Diagnostic> diagnostics;
    Error batchError = Error::None;
};

} // namespace cc::input
