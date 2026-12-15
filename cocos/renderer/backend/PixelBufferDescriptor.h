#pragma once
#include "base/Data.h"

#include "Macros.h"
#include "Types.h"
#include <algorithm>

CC_BACKEND_BEGIN

// Reverse only the rows of a completed, tightly packed readback.
inline void flipPixelRows(uint8_t* data, std::size_t rowBytes, std::size_t height)
{
    for (std::size_t y = 0; y < height / 2; ++y)
    {
        auto* row = data + y * rowBytes;
        std::swap_ranges(row, row + rowBytes, data + (height - 1 - y) * rowBytes);
    }
}

struct PixelBufferDescriptor
{
    PixelBufferDescriptor()                             = default;
    PixelBufferDescriptor(const PixelBufferDescriptor&) = default;
    PixelBufferDescriptor(PixelBufferDescriptor&& rhs)
        : _data(std::move(rhs._data)), _width(rhs._width), _height(rhs._height)
    {}

    explicit operator bool() const { return !_data.isNull(); }

    Data _data;
    int _width  = 0;
    int _height = 0;
};

CC_BACKEND_END
