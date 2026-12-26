#pragma once
#include "NativeOutput.h"
#include "FFInfo.h"
#include "VideoAsync.h"
#include "base/Ref.h"
#include "io/core/Stream.h"
#include "math/Vec2.h"
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace video::upload { struct Buffer; }
namespace video
{
	class VideoDecodeWorker;
	class CC_DLL Decoder : public cc::Ref
	{
	public:
		static cc::IntrusivePtr<Decoder> create(const std::string& path);
		static cc::IntrusivePtr<Decoder> createFromStream(cc::io::StreamPtr source);

		bool open(const std::string& path);
		// Supply a synchronous readable stream at offset zero. The decoder must
		// have sole use of its cursor until close, including during probing.
		bool openStream(cc::io::StreamPtr source);

		bool setup();
		bool setup(const cc::Size& target_size);

		bool isOpened() const;
		void close();
		enum class ReadResult { FrameReady, NeedInput, EndOfStream, Error };
		// A returned buffer is borrowed until the next frame read, seek or close.
		ReadResult readFrame(uint8_t** vbuf);
		// At most one frame is returned. NeedInput also means the next frame is not due yet.
		ReadResult readFrameAt(double seconds, uint8_t** vbuf);
		uint32_t read(uint8_t** vbuf);
		AVPixelFormat getReadFormat();

		// Seek to the first decoded frame at or after seconds, relative to the video start.
		// On success the next read returns the landing frame and actualSeconds gives its time.
		bool seekTime(double seconds, double& actualSeconds);
		// Frame-rate estimate for nonzero offsets. Use seekTime for VFR.
		bool seek(int64_t frameOffset);

		int64_t tell() const;
		double getFrameTime() const { return frameTime; }
		double getFrameDuration() const { return frameDuration; }
		uint64_t getGeneration() const { return generation; }

	protected:
		int64_t getTotalFrames() const;
		double getVideoFrameRateForPlayer();

	public:
		ffmpeg::ContainerInfo getInfo() const { return videoInfo; }
		/** video size after convert */
		cc::Size getVideoTargetSize() const { return targetSize; }

		// video stream info

		int64_t getVideoFrameCount(int index = -1) const;
		AVRational getVideoFrameRate(int index = -1) const;
		AVRational getVideoTimeBase(int index = -1) const;
		int64_t getVideoBitRate(int index = -1) const;
		AVPixelFormat getVideoFormat(int index = -1) const;
		std::string getVideoFormatName(int index = -1) const;
		cc::Size getVideoSize(int index = -1) const;

		// audio stream info

		int64_t getAudioFrameCount(int index = -1) const;
		AVRational getAudioTimeBase(int index = -1) const;
		int64_t getAudioBitRate(int index = -1) const;
		int getAudioSampleRate(int index = -1) const;
		int getAudioChannelCount(int index = -1) const;
		std::string getAudioChannelLayoutName(int index = -1) const;

		// container info

		double getContainerDuration() const;
		double getContainerStartTime() const;
		int64_t getContainerBitRate() const;
		size_t getVideoStreamCount() const;
		size_t getAudioStreamCount() const;

		// decoder info

		std::string getVideoDecoderName() const;
		AVPixelFormat getVideoDecoderHardwareFormat() const;
		AVPixelFormat getVideoDecoderSoftwareFormat() const;
		bool isVideoDecoderHardware() const;

		std::string getAudioDecoderName() const;

		// utils

		static std::string getPixelFormatName(AVPixelFormat format);
		static std::vector<std::string> getAllDecoderNames();
		static std::string queryDecoderLongName(const std::string& name);
		static std::string queryDecoderType(const std::string& name);
		static std::string queryDecoderID(const std::string& name);
		static bool queryDecoderSupportsHardware(const std::string& name);

	protected:
		Decoder();
		~Decoder() override;
		bool opened = false;

		uint32_t rawWidth = 0;
		uint32_t rawHeight = 0;
		cc::Size targetSize;

		AVRational timeBaseV{};
		int idxVideo = -1;
		int idxAudio = -1;
		int idxVideoAtInfo = -1;
		int idxAudioAtInfo = -1;

		AVPixelFormat swsFormat = AV_PIX_FMT_RGBA;

		ffmpeg::ContainerInfo videoInfo{};

	private:
		friend class VideoDecodeWorker;
		friend class VideoPlayback;
		bool openInput(cc::io::StreamPtr source, const char* name,
			bool decodeAudio = true, const std::atomic<bool>* stop = nullptr,
			const PlaybackOptions* asyncOptions = nullptr);
		int hardwareQueueCapacity() const;
		bool hasHardwareDecoder() const;
#if CC_VIDEO_DMABUF
		std::shared_ptr<native::Image> shareVideo();
#endif
#if defined(_WIN32)
		bool usesHardwareReadback() const;
#endif
		bool switchToSoftwareVideo();
		bool recoverSoftwareVideo(double failedSeconds, int64_t failedIndex);
#if CC_VIDEO_NATIVE_OUTPUT
		ReadResult acquireNativeImage(std::shared_ptr<native::Image>& output, const std::atomic<bool>& stop);
#endif
		ReadResult consumePendingFrame();
		ReadResult fillPendingFrame();
		ReadResult readFrameImpl(std::optional<double> deadline, uint8_t** vbuf,
			std::shared_ptr<upload::Buffer>* destination);
		ReadResult convertPendingFrame(uint8_t* const* data, const int* stride);
		size_t countContainerAudioTracks() const;
		void resetFrameState();

		struct FFmpegState;
		std::unique_ptr<FFmpegState> ffmpegState;

		int64_t currentFrame = -1;
		int64_t nextFrame = 0;
		double pendingTime = 0.0;
		double pendingDuration = 0.0;
		double frameTime = -1.0;
		double frameDuration = 0.0;
		bool readError = false;
		bool initialPosition = true;
		uint64_t generation = 0;
	};
}
