#pragma once

#include "platform/PlatformDefine.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cc
{

/** Distinguishes malformed UTF-8, offsets outside the slice and offsets inside an encoded scalar. */
enum class TextInputIndexError { none, invalidUtf8, outOfRange, notBoundary };

/** Converted zero-based offset, or the reason conversion failed. */
struct TextInputIndexResult
{
    std::size_t offset = 0;
    TextInputIndexError error = TextInputIndexError::none;
    explicit operator bool() const { return error == TextInputIndexError::none; }
};

/** Index of Unicode scalar boundaries for one UTF-8 string. Reuse it for repeated conversions of that text. */
class CC_DLL TextInputIndex
{
public:
    /** Index the supplied UTF-8 and mark the index invalid on malformed input. */
    explicit TextInputIndex(std::string_view utf8);
    /** Check whether the source is well-formed UTF-8. */
    bool valid() const { return !_boundaries.empty(); }

    /** Return the number of Unicode scalars in the slice. */
    TextInputIndexResult scalarCount() const;
    /** Convert a scalar index to a UTF-8 byte offset. */
    TextInputIndexResult utf8FromScalar(std::size_t scalar) const;
    /** Convert a scalar index to a UTF-16 code-unit offset. */
    TextInputIndexResult utf16FromScalar(std::size_t scalar) const;
    /** Convert a UTF-8 byte offset at a scalar boundary to a scalar index. */
    TextInputIndexResult scalarFromUtf8(std::size_t byte) const;
    /** Convert a UTF-16 code-unit offset at a scalar boundary to a scalar index. */
    TextInputIndexResult scalarFromUtf16(std::size_t codeUnit) const;

    /** Encode one Unicode scalar as UTF-8, or return an empty optional for an invalid scalar. */
    static std::optional<std::string> encode(char32_t scalar);

private:
    struct Boundary
    {
        std::size_t utf8;
        std::size_t utf16;
    };

    TextInputIndexResult scalarFrom(std::size_t offset, std::size_t Boundary::*member) const;

    std::vector<Boundary> _boundaries;
};

}  // namespace cc
