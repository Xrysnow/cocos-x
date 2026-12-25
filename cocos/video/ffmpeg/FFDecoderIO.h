#pragma once
#include "FFCodec.h"
#if defined(__ANDROID__)
#include "video/android/AndroidAv1.h"
#include <cstring>
#include <initializer_list>
#endif

namespace ffmpeg
{
	// Initial software selection and mid-stream recovery must use the same
	// decoder. The built-in "av1" decoder only implements hardware acceleration.
	inline const AVCodec* softwareVideoCodec(AVCodecID id)
	{
#if (defined(_WIN32) || (defined(__APPLE__) && defined(CC_USE_METAL))) && CC_ENABLE_VIDEO_TEXTURE
		if (id == AV_CODEC_ID_AV1)
		{
			if (const auto* codec = avcodec_find_decoder_by_name("libdav1d")) return codec;
			return avcodec_find_decoder_by_name("libaom-av1");
		}
#endif
#if defined(__ANDROID__)
		switch (id)
		{
		case AV_CODEC_ID_H264: return avcodec_find_decoder_by_name("h264");
		case AV_CODEC_ID_HEVC: return avcodec_find_decoder_by_name("hevc");
		case AV_CODEC_ID_VP9: return avcodec_find_decoder_by_name("vp9");
		case AV_CODEC_ID_AV1:
			for (const char* name : {"libdav1d", "libaom-av1", "av1"})
				if (const auto* codec = avcodec_find_decoder_by_name(name))
					return codec;
			return nullptr;
		default:
			break;
		}
#endif
		return avcodec_find_decoder(id);
	}

	// Both playback workers consume AVPackets and produce refcounted AVFrames.
	// For platform AV1 the unopened AVCodecContext carries stream metadata only.
	class DecoderIO final
	{
	public:
		bool open(Decoder& decoder, [[maybe_unused]] const AVStream& stream)
		{
#if defined(__ANDROID__)
			if (usePlatformAv1(decoder.getCodec()))
				return openPlatformAv1(stream);
#endif
			// Preserve the wrapper's open state without probing generic hardware.
			return decoder.Codec::open();
		}

		int open(AVCodecContext* context, const AVCodec* codec, [[maybe_unused]] const AVStream& stream)
		{
#if defined(__ANDROID__)
			if (usePlatformAv1(codec))
				return openPlatformAv1(stream) ? 0 : AVERROR_DECODER_NOT_FOUND;
#endif
			return avcodec_open2(context, codec, nullptr);
		}

		int send(AVCodecContext* context, const AVPacket* packet)
		{
#if defined(__ANDROID__)
			if (av1)
				return av1->send(packet);
#endif
			return avcodec_send_packet(context, packet);
		}

		int receive(AVCodecContext* context, AVFrame* frame)
		{
#if defined(__ANDROID__)
			if (av1)
				return av1->receive(frame);
#endif
			return avcodec_receive_frame(context, frame);
		}

		void flush(AVCodecContext* context)
		{
#if defined(__ANDROID__)
			if (av1)
				return av1->flush();
#endif
			avcodec_flush_buffers(context);
		}

	private:
#if defined(__ANDROID__)
		static bool usePlatformAv1(const AVCodec* codec)
		{
			return codec->id == AV_CODEC_ID_AV1 && std::strcmp(codec->name, "av1") == 0;
		}

		bool openPlatformAv1(const AVStream& stream)
		{
			av1 = video::AndroidAv1::create(*stream.codecpar, stream.time_base);
			return av1 != nullptr;
		}

		std::shared_ptr<video::AndroidAv1> av1;
#endif
	};
}
