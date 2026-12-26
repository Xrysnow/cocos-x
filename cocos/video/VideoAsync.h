#pragma once
#include "VideoPlayMode.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace video
{
	enum class AsyncVideoState { Opening, Ready, Seeking, Buffering, Ended, Failed, Closing, Closed };
	enum class AsyncVideoError { None, Open, FrameBudget, Decode, Seek, Present,
		AudioDecode, AudioOutput, Timestamp, BufferBudget };
	enum class AudioTrackState { Disabled, NoTrack, Preparing, Active, Ended, Failed };
	enum class MediaClock { Scheduler, AudioCalibrated, AudioUncalibrated, Monotonic };

	enum class DecodePolicy { Auto, Software };

	struct PlaybackOptions
	{
		PlayMode mode = PlayMode::STEP;
		bool audioEnabled = false;
		// Auto can use native images on Android, Apple, Linux and Windows for the standard Sprite.
		// Select Software for screenshots, custom materials or reusable RGBA.
		DecodePolicy decodePolicy = DecodePolicy::Auto;
		// Creation-only slots including the current picture. Zero selects each
		// automatic policy independently. Explicit depths bypass that queue's
		// memory budget, including on fallback. The caller owns memory sizing.
		int hardwareQueueDepth = 0; // Native direct output, automatic by resolution.
		int softwareQueueDepth = 0; // RGBA, automatic up to three slots within 64 MiB.
		static constexpr int maxQueueDepth = 18;
		static constexpr bool validQueueDepth(int depth)
		{
			return depth == 0 || (depth >= 2 && depth <= maxQueueDepth);
		}
	};

	// Main-thread view. Time and frame index describe the last presented frame.
	struct AsyncVideoSnapshot
	{
		AsyncVideoState state = AsyncVideoState::Opening;
		AsyncVideoError error = AsyncVideoError::None;
		uint64_t generation = 0;
		int64_t frame = -1;
		double seconds = -1.0;
		double duration = 0.0;
		int width = 0;
		int height = 0;
		size_t audioTracks = 0;
		size_t bufferedFrames = 0;
		size_t allocatedFrameBytes = 0;
		uint64_t skippedFrames = 0;
		// The media clock is independent of the last presented frame's seconds.
		double mediaSeconds = 0.0;
		std::optional<double> seekTargetSeconds;
		std::optional<double> seekActualSeconds;
		AudioTrackState audioState = AudioTrackState::Disabled;
		int selectedAudioStream = -1;
		MediaClock clock = MediaClock::Scheduler;
		bool clockValid = false;
		bool latencyValid = false;
		bool audioSuspended = false;
		std::optional<double> outputLatencySeconds;
		double bufferedAudioSeconds = 0.0;
		uint64_t audioUnderruns = 0;
		int deviceGeneration = 0;
		size_t bufferedPacketBytes = 0;
		size_t bufferedPackets = 0;
		bool timestampEstimated = false;
		uint64_t timestampGapFrames = 0;
		uint64_t timestampOverlapFrames = 0;
		double videoEndSeconds = 0.0;
		bool videoEnded = false;
		bool audioEnded = false;
		std::string errorStage;
		int backendError = 0;
		std::string errorMessage;
		// Linux, Windows and Apple require hardware evidence on the current frame.
		// Android reports hardware selection. Software recovery clears the flag.
		bool hardwareVideo = false;
		// Sticky for this session. Initial software selection is not a recovery.
		bool softwareFallback = false;
		size_t recoveryPacketBytes = 0;
		// RGBA frames queued directly from mapped Vulkan upload memory.
		uint64_t directUploadFrames = 0;
		// Active direct-output slots. Zero without a hardware queue.
		int hardwareQueueCapacity = 0;
		// Active RGBA slots. Zero before opening, on direct output and after close.
		int softwareQueueCapacity = 0;
	};
}
