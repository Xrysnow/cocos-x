#pragma once
#include <memory>

struct AVCodecParameters;
struct AVFrame;
struct AVPacket;
struct AVRational;

namespace video
{
	// Android software AV1 fallback for FFmpeg builds without a CPU AV1 decoder.
	// All operations, including destruction, belong to the decoding thread.
	class AndroidAv1 final
	{
	public:
		static std::shared_ptr<AndroidAv1> create(const AVCodecParameters& params, AVRational timeBase);
		~AndroidAv1();
		int send(const AVPacket* packet);
		int receive(AVFrame* frame);
		void flush();

	private:
		struct Impl;
		AndroidAv1();
		std::unique_ptr<Impl> impl;
	};
}
