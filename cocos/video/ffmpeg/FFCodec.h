#pragma once
#include "base/Ref.h"
#include "video/VideoCommon.h"
#include <vector>

namespace ffmpeg
{
	class DecoderIO;

	class Codec : public cc::Ref
	{
		static std::vector<const AVCodec*> allCodecs;
	public:
		static std::vector<const AVCodec*> getAllCodecs();
		static std::vector<const AVCodec*> getAllEncoders();
		static std::vector<const AVCodec*> getAllDecoders();
		static std::vector<const AVCodec*> getEncoders(
			AVMediaType type, AVCodecID id = AV_CODEC_ID_NONE, bool onlyHardware = false);
		static std::vector<const AVCodec*> getDecoders(
			AVMediaType type, AVCodecID id = AV_CODEC_ID_NONE, bool onlyHardware = false);
	protected:
		Codec();
		virtual ~Codec();
		virtual bool init(const AVCodec* codec_);
	public:

		static cc::IntrusivePtr<Codec> create(const AVCodec* codec);
		static cc::IntrusivePtr<Codec> createByName(const char* name, bool isEncoder = false);
		static cc::IntrusivePtr<Codec> createById(AVCodecID id, bool isEncoder = false);

		const AVCodec* getCodec() const { return codec; }
		AVCodecContext* getCodecContext() const { return codecContext; }

		virtual bool open();
		bool isOpen() const { return opened; }
		void setOption(const char* name, const char* value);
		void setOption(const char* name, int value);
		void setOption(const char* name, double value);
		void setGenericOption(const char* name, const char* value);
		// used by the Muxer for configuration purposes
		void setGlobalContainerHeader();

		void flushBuffers();

	protected:
		void clean();
		bool opened = false;
		AVCodecContext* codecContext = nullptr;
		const AVCodec* codec = nullptr;
	};

	class Decoder : public Codec {};

	class AudioDecoder : public Decoder
	{
	protected:
		bool init(const AVCodec* codec_) override;
	public:
		static cc::IntrusivePtr<AudioDecoder> createByName(const char* name);
		static cc::IntrusivePtr<AudioDecoder> createById(AVCodecID id);
	};

	class VideoDecoder : public Decoder
	{
	protected:
		bool init(const AVCodec* codec_) override;
	public:
		static cc::IntrusivePtr<VideoDecoder> createByName(const char* name);
		static cc::IntrusivePtr<VideoDecoder> createById(AVCodecID id);
		~VideoDecoder() override;
		bool open() override;
		bool openHardware(AVPixelFormat desiredSWFormat = AV_PIX_FMT_NONE);
		// Returns an owned, opened codec context for the audio/video worker.
		static AVCodecContext* openHardwareContext(const AVStream& stream, DecoderIO& io);
		AVPixelFormat getHardwareFormat() const;
		AVPixelFormat getSoftwareFormat() const;
		bool isHardware() const { return hwDeviceCtx != nullptr; }
	protected:
		AVBufferRef* hwDeviceCtx = nullptr;
		AVHWDeviceType hwDeviceType = AV_HWDEVICE_TYPE_NONE;
		AVPixelFormat hwFormat = AV_PIX_FMT_NONE;
		AVPixelFormat swFormat = AV_PIX_FMT_NONE;
	};
}
