#pragma once
#include "FFCodec.h"
#include "FFHardware.h"
#include "Vp9Alpha.h"
#if CC_VIDEO_LINUX_READBACK
#include "FFPointer.h"
#endif
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
#include "Dav1dDecoder.h"
#endif
#if defined(__ANDROID__)
#include "video/android/AndroidAv1.h"
#if CC_VIDEO_NATIVE_OUTPUT
#include "video/android/Vp9Surfaces.h"
#endif
#include <cstring>
#include <initializer_list>
#endif

namespace ffmpeg
{
	// Initial software selection and mid-stream recovery must use the same
	// decoder. The built-in "av1" decoder only implements hardware acceleration.
	inline const AVCodec* softwareVideoCodec(AVCodecID id)
	{
#if (CC_VIDEO_LINUX_READBACK || defined(_WIN32) || (defined(__APPLE__) && defined(CC_USE_METAL))) && CC_ENABLE_VIDEO_TEXTURE
		if (id == AV_CODEC_ID_AV1)
		{
			if (const auto* codec = avcodec_find_decoder_by_name("libdav1d")) return codec;
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
			if (const auto* codec = avcodec_find_decoder_by_name("libaom-av1")) return codec;
			return avcodec_find_decoder_by_name("av1");
#else
			return avcodec_find_decoder_by_name("libaom-av1");
#endif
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
		void configure(AVCodecContext& context, const AVStream& stream)
		{
#if defined(__ANDROID__) && CC_VIDEO_NATIVE_OUTPUT
			surfaces.reset();
			if (Vp9Alpha::tagged(stream) && context.codec && std::strcmp(context.codec->name, "vp9_mediacodec") == 0)
			{
				surfaces = std::make_unique<video::ahb::Vp9Surfaces>(context, stream);
				return;
			}
#endif
			alpha.configure(context, stream);
		}

		bool open(Decoder& decoder, [[maybe_unused]] const AVStream& stream)
		{
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
			if (useDav1d(decoder.getCodec()))
				return softwareAv1.open();
#elif defined(__ANDROID__)
			if (usePlatformAv1(decoder.getCodec()))
				return openPlatformAv1(stream);
#endif
			// Preserve the wrapper's open state without probing generic hardware.
			return decoder.Codec::open();
		}

		int open(AVCodecContext* context, const AVCodec* codec, [[maybe_unused]] const AVStream& stream)
		{
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
			if (useDav1d(codec))
				return softwareAv1.open() ? 0 : AVERROR_DECODER_NOT_FOUND;
#elif defined(__ANDROID__)
			if (usePlatformAv1(codec))
				return openPlatformAv1(stream) ? 0 : AVERROR_DECODER_NOT_FOUND;
#endif
			return avcodec_open2(context, codec, nullptr);
		}

		int send(AVCodecContext* context, const AVPacket* packet)
		{
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
			if (softwareAv1)
				return softwareAv1.send(*context, packet);
#endif
#if defined(__ANDROID__)
			if (av1)
				return av1->send(packet);
#if CC_VIDEO_NATIVE_OUTPUT
			if (surfaces)
				return surfaces->send(*context, packet);
#endif
#endif
			if (packet && alpha.enabled())
				return alpha.send(*context, *packet);
			return avcodec_send_packet(context, packet);
		}

		int receiveRaw(AVCodecContext* context, AVFrame* frame)
		{
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
			if (softwareAv1)
				return softwareAv1.receive(*frame);
#endif
#if defined(__ANDROID__)
			if (av1)
				return av1->receive(frame);
#if CC_VIDEO_NATIVE_OUTPUT
			if (surfaces)
				return surfaces->receive(*context, *frame);
#endif
#endif
			const int result = avcodec_receive_frame(context, frame);
			if (result >= 0 && alpha.enabled())
				return alpha.attach(*context, *frame);
			return result;
		}

#if CC_VIDEO_LINUX_READBACK
		int mapForConversion(AVCodecContext* context, AVFrame* frame)
		{
			if (!scratch && frame->format == AV_PIX_FMT_VAAPI)
				scratch = newFramePtr();
			return Hardware::download(*context, *frame, preferMap, scratch.get());
		}
#endif

		int receive(AVCodecContext* context, AVFrame* frame)
		{
			const int result = receiveRaw(context, frame);
#if CC_VIDEO_LINUX_READBACK
			if (result >= 0 && context->codec_type == AVMEDIA_TYPE_VIDEO && context->hw_device_ctx)
			{
				const int status = Hardware::download(*context, *frame, preferMap);
				if (status < 0)
					av_frame_unref(frame);
				return status;
			}
#endif
			return result;
		}

		void flush(AVCodecContext* context)
		{
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
			if (softwareAv1)
				return softwareAv1.flush();
#endif
#if defined(__ANDROID__)
			if (av1)
				return av1->flush();
#if CC_VIDEO_NATIVE_OUTPUT
			if (surfaces)
				surfaces->flush();
#endif
#endif
			alpha.flush();
			avcodec_flush_buffers(context);
		}

	private:
		Vp9Alpha alpha;
#if CC_VIDEO_LINUX_READBACK && defined(CC_VIDEO_DAV1D)
		static bool useDav1d(const AVCodec* codec)
		{
			return codec && codec->id == AV_CODEC_ID_AV1 && std::strcmp(codec->name, "av1") == 0;
		}

		Dav1dDecoder softwareAv1;
#endif
#if CC_VIDEO_LINUX_READBACK
		frame_ptr scratch;
		bool preferMap = true;
#endif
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
#if CC_VIDEO_NATIVE_OUTPUT
		std::unique_ptr<video::ahb::Vp9Surfaces> surfaces;
#endif
#endif
	};
}
