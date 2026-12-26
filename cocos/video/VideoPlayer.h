#pragma once
#include "VideoPlayMode.h"
#include "NativeOutput.h"
#include "2d/Sprite.h"
#include "io/core/Stream.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace video
{
	class Decoder;
	class VideoPlayback;
	enum class PlaybackUpdate;

	class CC_DLL Player : public cc::Sprite
	{
	public:
		static cc::IntrusivePtr<Player> create(const std::string& path);
		// The input must support seeking and have a dedicated cursor at offset zero.
		static cc::IntrusivePtr<Player> createFromStream(cc::io::StreamPtr source);
		// Open through FileUtils on the caller thread and decode on the worker.
		static cc::IntrusivePtr<Player> createAsync(std::string path,
			const PlaybackOptions& options = PlaybackOptions{PlayMode::REALTIME});
		// Shutdown cooperatively waits for the current stream operation to return.
		// An optional prompt, thread-safe cancel hook can unblock that operation.
		static cc::IntrusivePtr<Player> createAsync(cc::io::StreamPtr source, std::function<void()> cancel = {});
		static cc::IntrusivePtr<Player> createAsync(cc::io::StreamPtr source, std::function<void()> cancel,
			const PlaybackOptions& options);
		std::optional<AsyncVideoSnapshot> getAsyncSnapshot() const;
		void closeAsync();

		void startPlayback();
		void stopPlayback();
		void pausePlayback();
		void resumePlayback();
		/** Seek to a frame using the decoder's frame-rate estimate. */
		void seekFrame(uint32_t frame);
		/** Accept a media-time seek. Async completion is reported in the snapshot. */
		bool seekTime(double seconds);
		void setAudioVolume(float volume);
		float getAudioVolume() const;
		void setAudioMuted(bool muted);
		bool isAudioMuted() const;
		/** In MANUAL mode, advance by a finite nonnegative number of seconds. */
		void advance(double dt);
		/** In MANUAL mode, try to publish the next decoded frame. */
		void advanceFrame();
		void cleanup() override;
		void onEnter() override;
		void onExit() override;

		/** see PlayMode */
		void setPlayMode(PlayMode m);
		/** used for PlayMode::STEP mode */
		void setStep(double seconds);
		/** auto invoke removeFromParentAndCleanup when finished */
		void setAutoRemove(bool b) { autoRemove = b; }
		/** set callback when finished */
		void setVideoEndCallback(const std::function<void()>& func);
		/** save current frame to file */
		void saveCurrentFrame(const std::string& path);

		// Async players expose a snapshot instead of a worker-owned decoder.
		Decoder* getDecoder() const;

	protected:
		Player();
		~Player() override;
#if defined(__ANDROID__)
		using cc::Sprite::setTextureCoords;
		void setTextureCoords(const cc::Rect& rect, cc::V3F_C4B_T2F_Quad* quad) override;
#endif

	private:
		static cc::IntrusivePtr<Player> createWithDecoder(Decoder* source);
		bool initPlayback(Decoder* source);
		bool initVideoTexture(const cc::Size& size, bool replace);
		cc::Size getFrameSize() const;
		void applyPlaybackUpdate(PlaybackUpdate update);
		void syncPlaybackSchedule();
		bool presentFrame(const uint8_t* pixels);
		void finishPlayback();

		std::unique_ptr<VideoPlayback> playback;
		bool autoRemove = false;
		bool asyncTextureReady = false;
#if (defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE) || CC_VIDEO_DMABUF
		cc::IntrusivePtr<cc::backend::TextureBackend> chroma;
#endif
#if CC_VIDEO_DMABUF
		cc::IntrusivePtr<cc::backend::TextureBackend> alphaPlane;
#endif
		bool nativeBinding = false;
#if defined(__ANDROID__)
		cc::Rect androidUV{0, 0, 1, 1};
		bool androidAlpha = false;
#endif
		std::function<void()> videoEndCallback;
	};
}
