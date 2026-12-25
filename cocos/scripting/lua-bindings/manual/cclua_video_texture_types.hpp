#pragma once
#include "lua_conversion/lua_conversion.hpp"
#include "video/VideoAsync.h"
#include <iterator>
#include <string_view>
extern "C"
{
#include "libavutil/rational.h"
}

namespace lua
{
LUA_TO_LUA_STRUCT2(AVRational, num, den);

namespace video_detail
{
	inline bool stringArgument(lua_State* L, int index)
	{
		return lua_type(L, index) == LUA_TSTRING;
	}

	inline bool readOption(lua_State* L, video::PlaybackOptions& options)
	{
		if (!stringArgument(L, -2))
			return false;
		size_t size = 0;
		const char* name = lua_tolstring(L, -2, &size);
		const std::string_view key(name, size);
		if (key == "audioEnabled" && lua_isboolean(L, -1))
		{
			options.audioEnabled = lua_toboolean(L, -1) != 0;
			return true;
		}
		if (lua_type(L, -1) != LUA_TNUMBER)
			return false;
		const auto value = lua_tonumber(L, -1);
		if (key == "hardwareQueueDepth" || key == "softwareQueueDepth")
		{
			// Check the range before casting, including NaN and infinities.
			if (!(value >= 0 && value <= video::PlaybackOptions::maxQueueDepth))
				return false;
			const int depth = static_cast<int>(value);
			if (value != depth || !video::PlaybackOptions::validQueueDepth(depth))
				return false;
			if (key == "hardwareQueueDepth")
				options.hardwareQueueDepth = depth;
			else
				options.softwareQueueDepth = depth;
			return true;
		}
		if (key == "decodePolicy")
		{
			for (auto policy : {video::DecodePolicy::Auto, video::DecodePolicy::Software})
				if (value == static_cast<lua_Number>(policy))
				{
					options.decodePolicy = policy;
					return true;
				}
		}
		else if (key == "mode")
		{
			using video::PlayMode;
			for (auto mode : {PlayMode::STEP, PlayMode::REALTIME, PlayMode::FRAME, PlayMode::MANUAL})
				if (value == static_cast<lua_Number>(mode))
				{
					options.mode = mode;
					return true;
				}
		}
		return false;
	}
}

template<>
struct to_native<video::PlaybackOptions>
{
	static bool F(lua_State* L, int lo, video::PlaybackOptions* outValue, const char* = "")
	{
		LUA_CHECK_TO_NATIVE;
		if (!lua_istable(L, lo))
			return false;
		video::PlaybackOptions options;
		options.mode = video::PlayMode::REALTIME;
		// A misspelled opt-out must never silently select external images.
		lua_pushnil(L);
		while (lua_next(L, lo))
		{
			if (!video_detail::readOption(L, options))
			{
				lua_settop(L, top);
				return false;
			}
			lua_pop(L, 1);
		}
		if (options.audioEnabled && options.mode != video::PlayMode::REALTIME)
			return false;
		*outValue = options;
		return true;
	}
};

template<>
struct to_lua<video::AsyncVideoSnapshot>
{
	static void F(lua_State* L, const video::AsyncVideoSnapshot& inValue)
	{
		if (!L) return;
		lua_createtable(L, 0, 42);
		const auto writeName = [L](const char* key, auto value, const auto& names) {
			const auto index = static_cast<size_t>(value);
			lua_pushstring(L, index < std::size(names) ? names[index] : "unknown");
			lua_setfield(L, -2, key);
		};
		static constexpr const char* states[] = {
			"opening", "ready", "seeking", "buffering", "ended", "failed", "closing", "closed" };
		static constexpr const char* errors[] = { "none", "open", "frame_budget", "decode", "seek",
			"present", "audio_decode", "audio_output", "timestamp", "buffer_budget" };
		static constexpr const char* audioStates[] = { "disabled", "no_track", "preparing", "active", "ended", "failed" };
		static constexpr const char* clocks[] = { "scheduler", "audio_calibrated", "audio_uncalibrated", "monotonic" };
		writeName("state", inValue.state, states);
		writeName("error", inValue.error, errors);
		writeName("audioState", inValue.audioState, audioStates);
		writeName("clock", inValue.clock, clocks);
		LUA_FOR_EACH(LUA_FIELD_TO_LUA, generation, frame, seconds, duration, width, height, audioTracks,
			bufferedFrames, allocatedFrameBytes, skippedFrames)
		LUA_FOR_EACH(LUA_FIELD_TO_LUA, mediaSeconds, seekTargetSeconds, seekActualSeconds, selectedAudioStream,
			clockValid, latencyValid, audioSuspended, outputLatencySeconds, bufferedAudioSeconds, audioUnderruns)
		LUA_FOR_EACH(LUA_FIELD_TO_LUA, deviceGeneration, bufferedPacketBytes, bufferedPackets, timestampEstimated,
			timestampGapFrames, timestampOverlapFrames, videoEndSeconds, videoEnded, audioEnded)
		LUA_FOR_EACH(LUA_FIELD_TO_LUA, errorStage, backendError, errorMessage, softwareFallback, recoveryPacketBytes,
			hardwareVideo, directUploadFrames, hardwareQueueCapacity, softwareQueueCapacity)
	}
};
}
