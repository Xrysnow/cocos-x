#pragma once
#include <cstdint>

struct AVCodecContext;
struct AVFrame;
struct AVPacket;
struct AVStream;

namespace ffmpeg
{
	// WebM stores a second VP9 bitstream in BlockAdditional, not a second track.
	class Vp9Alpha final
	{
	public:
		Vp9Alpha() = default;
		~Vp9Alpha();
		Vp9Alpha(const Vp9Alpha&) = delete;
		Vp9Alpha& operator=(const Vp9Alpha&) = delete;

		static bool tagged(const AVStream& stream);
		static int payload(const AVPacket& packet, const uint8_t*& data);
		static bool allowHardware(const AVStream& stream);
		static const AVFrame* mask(const AVFrame& color);
		void configure(AVCodecContext& color, const AVStream& stream);
		void flush();
		int send(AVCodecContext& color, const AVPacket& packet) const;
		int attach(const AVCodecContext& color, AVFrame& frame);
		bool enabled() const { return active; }

	private:
		int open(const AVCodecContext& color, const AVFrame& frame);
		AVCodecContext* decoder = nullptr;
		bool active = false;
	};
}
