#pragma once
#include "video/ffmpeg/FFPointer.h"
#include <deque>

namespace video::ahb
{
	struct Reader;

	// MediaCodec buffers several packets before producing a Surface frame.
	// Drive both decoders at packet time, pairing their independent outputs by PTS.
	class Vp9Surfaces final
	{
	public:
		struct Mask
		{
			std::shared_ptr<Reader> reader;
			ffmpeg::frame_ptr frame;
		};
		Vp9Surfaces(AVCodecContext& color, const AVStream& stream);
		Vp9Surfaces(const Vp9Surfaces&) = delete;
		Vp9Surfaces& operator=(const Vp9Surfaces&) = delete;
		~Vp9Surfaces();
		int send(AVCodecContext& color, const AVPacket* packet);
		int receive(AVCodecContext& color, AVFrame& frame);
		void flush();
		static const Mask* mask(const AVFrame& frame);

	private:
		int open(const AVCodecContext& color);
		using Outputs = std::deque<ffmpeg::frame_ptr>;
		static int submit(AVCodecContext& decoder, const AVPacket* packet, Outputs& output);
		static int poll(AVCodecContext& decoder, Outputs& output);
		struct Block { int64_t pts; bool masked; };
		std::deque<Block> blocks;
		std::shared_ptr<Reader> reader;
		AVCodecContext* codec = nullptr;
		Outputs colors, masks;
		bool draining = false;
		int frameRate = 0;
	};
}
