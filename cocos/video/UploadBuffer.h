#pragma once
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace video::upload
{
	inline constexpr size_t frameBudget = 64 * 1024 * 1024;

	struct Write
	{
		std::unique_lock<std::mutex> lock;
		uint8_t* pixels = nullptr;
		size_t allocated = 0;
	};
}
