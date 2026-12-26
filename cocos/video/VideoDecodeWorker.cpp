#include "VideoDecodeWorker.h"
#include "NativeFrame.h"
#include "VideoCommon.h"
#include "UploadBuffer.h"
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
#include "android/VideoUpload.h"
#endif
#include "VideoDecoder.h"
#include "VideoAVDecoder.h"
#include "VideoAudioSink.h"
#include "audio/AudioEngine.h"
#include "audio/platform/AudioPlatform.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <chrono>
#include <deque>
#include <limits>
#include <list>
#include <mutex>
#include <thread>

using namespace video;
using namespace cc;
using namespace cc::io;

namespace
{
	// A fallback may still have valid native pictures waiting for presentation.
	constexpr size_t frameCapacity = maxQueuedImages + PlaybackOptions::maxQueueDepth;

	struct SoftwareQueue
	{
		size_t bytes; // Per RGBA frame, including FFmpeg padding.
		int slots;
	};

	constexpr size_t softwareBudget(int requested)
	{
		return requested ? std::numeric_limits<size_t>::max() : upload::frameBudget;
	}

	constexpr SoftwareQueue softwareQueue(size_t width, size_t height, int requested)
	{
		// FFmpeg takes an int stride. The padded frame and total allocation
		// counters must also be representable for caller-sized queues.
		if (!width || !height || width > std::numeric_limits<int>::max() / 4 ||
			height > std::numeric_limits<int>::max() || !PlaybackOptions::validQueueDepth(requested))
			return {};
		const size_t budget = softwareBudget(requested);
		const size_t required = requested ? requested : 2; // Current picture and a writable slot.
		const size_t maxPixels = (budget / required - AV_INPUT_BUFFER_PADDING_SIZE) / 4;
		if (width > maxPixels / height)
			return {};
		const size_t bytes = width * height * 4 + AV_INPUT_BUFFER_PADDING_SIZE;
		return {bytes, requested ? requested : static_cast<int>(std::min<size_t>(3, budget / bytes))};
	}

	// Bound scheduling tolerance by both the actual PTS spacing and a
	// 60 Hz render interval. Never infer an interval across a seek.
	double renderInterval(double spacing)
	{
		return std::clamp(spacing, 0.0, 1.0 / 60.0);
	}

	bool hardwarePicture(const VideoDecodeWorker::Frame& frame)
	{
#if CC_VIDEO_LINUX_READBACK
		return frame.hardwareDecoded;
#else
		return frame.nativeImage != nullptr;
#endif
	}

	bool useRenderInterval([[maybe_unused]] const VideoDecodeWorker::Frame& frame)
	{
#if CC_VIDEO_LINUX_READBACK
		// Both Linux paths use the same RGBA presentation queue.
		return true;
#elif CC_VIDEO_VT
		// A coarse audio clock can straddle two VP9 timestamps on one
		// render tick. Keep the same tolerance when using software RGBA.
		return frame.vp9Alpha || hardwarePicture(frame);
#else
		return hardwarePicture(frame);
#endif
	}

	bool superseded(const VideoDecodeWorker::Frame& current, double next, double clock)
	{
		// Permit one missed tick plus the same half-tick uncertainty used
		// for selection. Both the producer and consumer use this cutoff.
		const double grace = useRenderInterval(current) ? 1.5 * renderInterval(next - current.seconds) : 0.0;
		return next + grace <= clock;
	}
}

struct VideoDecodeWorker::State
{
	struct Seek
	{
		uint64_t generation;
		double seconds;
		std::optional<uint32_t> frame;
	};

	explicit State(std::function<void()> cancel, const PlaybackOptions& options)
		: cancel(std::move(cancel)), options(options), mode(options.mode) {}

	void close()
	{
		if (stop.exchange(true))
			return;
		std::unique_lock control(outputControl);
		std::shared_ptr<VideoAudioSink> output;
		{
			std::lock_guard lock(mutex);
			clearReady();
			output = sink;
		}
		changed.notify_all();
		if (output)
			output->close();
		control.unlock();
		if (cancel && !finished->load())
		{
			try { cancel(); }
			catch (...) { /* The stop flag still interrupts subsequent AVIO calls. */ }
		}
	}

	// Worker only. Reserve room for a heap fallback in every logical slot.
	// The extra mapped buffers cover uploads still owned by the frame ring.
	upload::Write beginWrite(Frame& frame, size_t bytes)
	{
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
		if (!uploadAttempted)
		{
			uploadAttempted = true;
			uploads = upload::create(bytes, slots, softwareBudget(options.softwareQueueDepth));
		}
		auto mapped = upload::acquire(uploads, frame.upload);
		if (mapped.pixels)
			return mapped;
#endif
		upload::Write write;
		if (!frame.rgba)
		{
			frame.rgba = std::make_unique<uint8_t[]>(bytes);
			write.allocated = bytes;
		}
		write.pixels = frame.rgba.get();
		return write;
	}

	bool finishNative(Frame& frame, const SoftwareQueue& software, size_t& allocated)
	{
		if (!frame.nativeImage) return false;
#if defined(_WIN32)
		if (frame.nativeImage->readback)
		{
			auto write = beginWrite(frame, software.bytes);
			allocated = write.allocated;
			return d3d::readback(*frame.nativeImage, write.pixels);
		}
#endif
		return true;
	}

	void releaseSlot(int slot)
	{
		used[slot] = false;
		frames[slot].upload.reset();
		// A decoder can block waiting for these images before it produces
		// another frame. Vulkan retains its own references for in-flight draws.
		frames[slot].nativeImage.reset();
	}

	void requestFallback(int slot, size_t keep)
	{
		fallbackSeconds = frames[slot].seconds;
		fallbackIndex = frames[slot].index;
		fallbackRequested = true;
		while (ready.size() > keep)
		{
			releaseSlot(ready.back());
			ready.pop_back();
		}
		eof = false;
		changed.notify_one();
	}

	void configureQueue(int hardwareSlots, const SoftwareQueue& software)
	{
		info.hardwareQueueCapacity = hardwareSlots;
		info.softwareQueueCapacity = hardwareSlots ? 0 : software.slots;
		slots = hardwareSlots ? hardwareSlots : software.slots;
	}

#if CC_VIDEO_DMABUF
	// Keep already queued surfaces visible. Retry the same pending frame in
	// the RGBA queue, preserving the VA decoder and the audio timeline.
	void beginReadback(int slot, const SoftwareQueue& software)
	{
		releaseSlot(slot);
		if (!software.slots)
		{
			error = AsyncVideoError::FrameBudget;
			info.errorStage = "DMA-BUF readback";
			return;
		}
		firstSlot = slots;
		configureQueue(0, software);
	}
#endif

	void beginSoftware(const SoftwareQueue& software)
	{
		info.hardwareVideo = false;
		info.softwareFallback = true;
		fallbackRequested = false;
		eof = false;
		info.videoEnded = false;
		// Use separate slots while direct pictures are still in flight.
		// Hardware readback already uses the RGBA pool and must reuse it.
		if (info.hardwareQueueCapacity) firstSlot = slots;
		configureQueue(0, software);
	}

	void clearReady()
	{
		for (const auto slot : ready)
			releaseSlot(slot);
		ready.clear();
	}

	int freeSlot() const
	{
		for (int i = firstSlot; i < firstSlot + slots; ++i)
			if (!used[i])
				return i;
		return -1;
	}

	void updateMonotonic()
	{
		const auto now = AudioInternal::playbackTime();
		if (monotonic && monotonicAdvancing)
			info.mediaSeconds += std::chrono::duration<double>(now - monotonicStamp).count();
		monotonicStamp = now;
	}

	std::mutex mutex;
	// Serializes caller controls with initial sink publication. It is never
	// acquired while holding mutex; sink methods likewise run without mutex.
	std::mutex outputControl;
	std::condition_variable changed;
	std::atomic<bool> stop{false};
	bool fallbackRequested = false;
	double fallbackSeconds = -1.0;
	double historyFloor = -1.0;
	int64_t fallbackIndex = -1;
	const std::shared_ptr<std::atomic<bool>> finished = std::make_shared<std::atomic<bool>>(false);
	const std::function<void()> cancel;
	const PlaybackOptions options;
	bool holdAudioForVideo = false;
	PlayMode mode;
	bool playbackActive = false;
	float volume = 1.0f;
	bool muted = false;
	double frameRate = 0.0;
	std::shared_ptr<VideoAudioSink> sink;
	bool monotonic = false, monotonicAdvancing = false;
	std::chrono::steady_clock::time_point monotonicStamp = AudioInternal::playbackTime();
	std::optional<Seek> pendingSeek;
	uint64_t generation = 0, presentedGeneration = std::numeric_limits<uint64_t>::max();
	bool opened = false;
	bool eof = false;
	AsyncVideoError error = AsyncVideoError::None;
	AsyncVideoSnapshot info;
	int firstSlot = 0, slots = 0;
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
	bool uploadAttempted = false;
	std::shared_ptr<upload::Pool> uploads;
#endif
	std::array<Frame, frameCapacity> frames;
	std::array<bool, frameCapacity> used{};
	std::deque<int> ready;
};

// A reaper joins completed threads without waiting on the Player's thread.
struct VideoDecodeWorker::Threads
{
	struct Entry
	{
		std::weak_ptr<State> state;
		std::shared_ptr<std::atomic<bool>> finished;
		std::thread thread;
		bool exited = false;
	};

	Threads() : reaper([this] { reap(); }) {}

	~Threads()
	{
		std::list<Entry> remaining;
		{
			std::lock_guard lock(mutex);
			shutdown = true;
			remaining.splice(remaining.end(), workers);
		}
		changed.notify_one();
		for (auto& entry : remaining)
			if (auto state = entry.state.lock())
				state->close();
		for (auto& entry : remaining)
		{
			entry.thread.join();
			entry.finished->store(true);
		}
		reaper.join();
	}

	void reap()
	{
		std::unique_lock lock(mutex);
		for (;;)
		{
			const auto completed = [this] {
				return std::find_if(workers.begin(), workers.end(), [](const Entry& entry) { return entry.exited; });
			};
			changed.wait(lock, [&] { return shutdown || completed() != workers.end(); });
			if (shutdown)
				return;
			const auto it = completed();
			auto entry = std::move(*it);
			workers.erase(it);
			lock.unlock();
			entry.thread.join();
			entry.finished->store(true);
			lock.lock();
		}
	}

	void launch(std::shared_ptr<State> state, StreamPtr source)
	{
		std::lock_guard lock(mutex);
		workers.push_back({state, state->finished, {}});
		auto& entry = workers.back();
		try
		{
			entry.thread = std::thread([this, &entry, state, source = std::move(source)]() mutable {
				useWorkerLogging();
				try { run(*state, std::move(source)); }
				catch (...)
				{
					std::shared_ptr<VideoAudioSink> output;
					{
						std::lock_guard lock(state->mutex);
						state->error = state->opened ? AsyncVideoError::Decode : AsyncVideoError::Open;
						state->info.errorStage = "worker";
						state->info.errorMessage = "Unexpected exception in media worker";
						output = state->sink;
					}
					if (output)
						output->close();
				}
				state.reset();
				std::lock_guard lock(mutex);
				entry.exited = true;
				changed.notify_one();
			});
		}
		catch (...)
		{
			workers.pop_back();
			throw;
		}
	}

	static Threads& instance()
	{
		static Threads threads;
		return threads;
	}

	std::mutex mutex;
	std::condition_variable changed;
	std::list<Entry> workers;
	bool shutdown = false;
	std::thread reaper;
};

VideoDecodeWorker::VideoDecodeWorker(std::shared_ptr<State> state) : state(std::move(state)) {}

std::unique_ptr<VideoDecodeWorker> VideoDecodeWorker::create(StreamPtr source, std::function<void()> cancel)
{
	return create(std::move(source), std::move(cancel), PlaybackOptions{});
}

std::unique_ptr<VideoDecodeWorker> VideoDecodeWorker::create(StreamPtr source, std::function<void()> cancel,
	const PlaybackOptions& options)
{
	if (!source || !source->isOpen() ||
		!hasCapability(source->capabilities(), Capability::Read | Capability::Seek) ||
		!PlaybackOptions::validQueueDepth(options.hardwareQueueDepth) ||
		!PlaybackOptions::validQueueDepth(options.softwareQueueDepth) ||
		(options.audioEnabled && options.mode != PlayMode::REALTIME))
		return nullptr;

	try
	{
		auto state = std::make_shared<State>(std::move(cancel), options);
		auto worker = std::unique_ptr<VideoDecodeWorker>(new VideoDecodeWorker(state));
		Threads::instance().launch(std::move(state), std::move(source));
		return worker;
	}
	catch (...)
	{
		return nullptr;
	}
}

VideoDecodeWorker::~VideoDecodeWorker()
{
	requestClose();
}

void VideoDecodeWorker::requestClose()
{
	state->close();
}

std::shared_ptr<const std::atomic<bool>> VideoDecodeWorker::completion() const
{
	return state->finished;
}

std::optional<uint64_t> VideoDecodeWorker::seek(uint32_t frame)
{
	std::lock_guard control(state->outputControl);
	std::shared_ptr<VideoAudioSink> output;
	uint64_t generation;
	double seconds;
	{
		std::lock_guard lock(state->mutex);
		if (state->stop || state->finished->load() || (state->opened && frame && state->frameRate <= 0.0))
			return {};
		seconds = frame && state->frameRate > 0.0 ? frame / state->frameRate : 0.0;
		if (state->opened && state->info.duration > 0 && seconds > state->info.duration)
			return {};
		generation = ++state->generation;
		state->clearReady();
		state->pendingSeek = State::Seek{generation, seconds, frame};
		state->error = AsyncVideoError::None;
		state->eof = false;
		state->info.seekTargetSeconds = seconds;
		state->info.seekActualSeconds.reset();
		state->info.mediaSeconds = seconds;
		state->info.clockValid = false;
		state->info.bufferedAudioSeconds = 0.0;
		state->monotonic = state->monotonicAdvancing = false;
		state->info.state = AsyncVideoState::Seeking;
		output = state->sink;
	}
	if (output)
		output->reset(generation, seconds, state->holdAudioForVideo);
	state->changed.notify_one();
	return generation;
}

std::optional<uint64_t> VideoDecodeWorker::seekTime(double seconds)
{
	if (!std::isfinite(seconds) || seconds < 0.0 ||
		seconds > static_cast<double>(std::numeric_limits<int64_t>::max() / AV_TIME_BASE))
		return {};
	std::lock_guard control(state->outputControl);
	std::shared_ptr<VideoAudioSink> output;
	uint64_t generation;
	{
		std::lock_guard lock(state->mutex);
		if (state->stop || state->finished->load() || (state->opened && state->info.duration > 0 && seconds > state->info.duration))
			return {};
		generation = ++state->generation;
		state->clearReady();
		state->pendingSeek = State::Seek{generation, seconds, {}};
		state->error = AsyncVideoError::None;
		state->eof = false;
		state->info.seekTargetSeconds = seconds;
		state->info.seekActualSeconds.reset();
		state->info.mediaSeconds = seconds;
		state->info.clockValid = false;
		state->info.bufferedAudioSeconds = 0.0;
		state->monotonic = state->monotonicAdvancing = false;
		state->info.state = AsyncVideoState::Seeking;
		output = state->sink;
	}
	if (output)
		output->reset(generation, seconds, state->holdAudioForVideo);
	state->changed.notify_one();
	return generation;
}

void VideoDecodeWorker::setMode(PlayMode mode)
{
	std::lock_guard control(state->outputControl);
	std::shared_ptr<VideoAudioSink> output;
	{
		std::lock_guard lock(state->mutex);
		state->updateMonotonic();
		state->mode = mode;
		state->monotonicAdvancing = false;
		output = state->sink;
	}
	if (output)
		output->setPlaybackAllowed(false);
	state->changed.notify_one();
}

void VideoDecodeWorker::setPlaybackActive(bool active)
{
	std::lock_guard control(state->outputControl);
	std::shared_ptr<VideoAudioSink> output;
	bool allowed;
	{
		std::lock_guard lock(state->mutex);
		state->updateMonotonic();
		state->playbackActive = active;
		state->monotonicAdvancing = state->monotonic && active &&
			state->mode == PlayMode::REALTIME;
		output = state->sink;
		allowed = active && state->mode == PlayMode::REALTIME && !state->stop;
	}
	if (output)
	{
		output->setPlaybackAllowed(allowed);
		const auto snapshot = output->snapshot();
		std::lock_guard lock(state->mutex);
		if (snapshot.generation == state->generation && state->mode == PlayMode::REALTIME &&
			!state->monotonic && snapshot.clockValid)
			state->info.mediaSeconds = snapshot.mediaSeconds;
	}
	state->changed.notify_one();
}

void VideoDecodeWorker::setAudioVolume(float volume)
{
	if (!std::isfinite(volume))
		return;
	std::lock_guard control(state->outputControl);
	std::shared_ptr<VideoAudioSink> output;
	bool muted;
	{
		std::lock_guard lock(state->mutex);
		state->volume = std::clamp(volume, 0.0f, 1.0f);
		muted = state->muted;
		output = state->sink;
	}
	if (output)
		output->setGain(std::clamp(volume, 0.0f, 1.0f), muted);
}

void VideoDecodeWorker::setAudioMuted(bool muted)
{
	std::lock_guard control(state->outputControl);
	std::shared_ptr<VideoAudioSink> output;
	float volume;
	{
		std::lock_guard lock(state->mutex);
		state->muted = muted;
		volume = state->volume;
		output = state->sink;
	}
	if (output)
		output->setGain(volume, muted);
}

bool VideoDecodeWorker::pollRenderer()
{
#if CC_VIDEO_NATIVE_OUTPUT
	if (state->options.decodePolicy != DecodePolicy::Auto)
		return false;
	std::lock_guard lock(state->mutex);
	if (state->stop || state->error != AsyncVideoError::None || state->pendingSeek ||
		state->fallbackRequested || state->info.softwareFallback)
		return false;
	if (presented >= 0 && state->presentedGeneration == state->generation)
	{
		const auto& image = state->frames[presented].nativeImage;
		if (image && image->pool->failed)
		{
			state->requestFallback(presented, 0);
			return true;
		}
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
		if (image && image->pool->draining)
		{
			// The current picture is still drawable. Rebuild software video
			// behind the contiguous prefix that needs no descriptor writes.
			// Use a real queued PTS as the handoff. If everything through
			// EOF is already prepared, there is nothing left to decode.
			if (!state->ready.empty())
			{
				size_t keep = 0;
				while (keep < state->ready.size())
				{
					const auto& next = state->frames[state->ready[keep]].nativeImage;
					if (!next || next->pool != image->pool || !next->bindingReady)
						break;
					++keep;
				}
				if (keep == state->ready.size())
				{
					if (state->eof) return false;
					--keep;
				}
				state->requestFallback(state->ready[keep], keep);
			}
			return false;
		}
#endif
	}
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
	for (size_t i = 0; i < state->ready.size(); ++i)
	{
		const int slot = state->ready[i];
		const auto& image = state->frames[slot].nativeImage;
		if (!image)
			continue;
		if (image->importFailed || (image->pool->draining && !image->bindingReady))
		{
			state->requestFallback(slot, i);
			break;
		}
		native::prefetch(image);
	}
#endif
#endif
	return false;
}

VideoDecodeWorker::Read VideoDecodeWorker::take(std::optional<double> deadline, bool latest)
{
	std::unique_lock lock(state->mutex);
	// MediaCodec may be blocking the worker's clock poll. Before repeating a
	// picture, check actual consumption without holding the frame queue lock.
	if (latest && deadline && state->sink && state->info.hardwareVideo && !state->monotonic &&
		state->info.clockValid && state->playbackActive && !state->ready.empty() &&
		state->frames[state->ready.front()].seconds > *deadline)
	{
		const auto output = state->sink;
		const auto generation = state->generation;
		lock.unlock();
		const auto now = output->tryPlaybackTime(generation);
		lock.lock();
		if (generation != state->generation)
			return {ReadStatus::Waiting};
		if (now && !state->monotonic && state->info.clockValid)
		{
			state->info.mediaSeconds = std::max(state->info.mediaSeconds, *now);
			deadline = state->info.mediaSeconds;
		}
	}
	if (state->stop)
		return {ReadStatus::Closed};
#if CC_VIDEO_DMABUF
	// A silent player has no audio sink. Pass its scheduler deadline to
	// the worker even when the RGBA queue is empty after import failure.
	if (!state->options.audioEnabled && latest && deadline && state->mode == PlayMode::REALTIME)
		state->info.mediaSeconds = *deadline;
#endif
	if (state->ready.empty())
	{
		if (state->error != AsyncVideoError::None)
			return {ReadStatus::Error};
		const bool audible = state->options.audioEnabled && state->mode == PlayMode::REALTIME;
		const bool complete = !state->fallbackRequested && state->eof && (!audible || !state->playbackActive || state->info.audioEnded &&
			state->info.clockValid && state->info.mediaSeconds >= state->info.videoEndSeconds);
		return {complete ? ReadStatus::EndOfStream : ReadStatus::Waiting};
	}

	const auto cutoff = deadline ? std::nextafter(*deadline, std::numeric_limits<double>::infinity()) :
		std::numeric_limits<double>::infinity();
	const auto& next = state->frames[state->ready.front()];
	// A tick just before a PTS boundary should use the nearer picture.
	// The landing is already selected by the decoder. It can be displayed
	// promptly without changing its PTS or waiting for a coarse audio poll.
	double lead = 0.0;
	if (useRenderInterval(next) && state->mode == PlayMode::REALTIME && deadline)
	{
		if (latest && presented >= 0 && state->presentedGeneration == state->generation)
			lead = 0.5 * renderInterval(next.seconds - state->frames[presented].seconds);
		else if (!latest)
			lead = 0.5 * renderInterval(next.duration);
	}
	if (next.seconds > cutoff + lead)
		return {ReadStatus::NotDue};

	// A worker can publish between pollRenderer() and take(), including
	// just after a seek. Recheck before popping an unprepared picture.
	const auto needsSoftware = [&]() {
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
		const auto slot = state->ready.front();
		const auto& image = state->frames[slot].nativeImage;
		if (!image || !image->pool->draining || image->bindingReady ||
			state->fallbackRequested || state->info.softwareFallback)
			return false;
		state->requestFallback(slot, 0);
		return true;
#else
		return false;
#endif
	};
	if (needsSoftware())
		return {ReadStatus::Waiting};
	if (presented >= 0)
		state->releaseSlot(presented);
	state->presentedGeneration = state->generation;
	presented = state->ready.front();
	state->ready.pop_front();
	size_t skipped = 0;
	while (latest && !state->ready.empty() &&
		superseded(state->frames[presented], state->frames[state->ready.front()].seconds, cutoff) &&
		!needsSoftware())
	{
		state->releaseSlot(presented);
		presented = state->ready.front();
		state->ready.pop_front();
		++skipped;
	}
	if (state->options.audioEnabled && hardwarePicture(state->frames[presented]))
		state->historyFloor = state->frames[presented].seconds;
	state->changed.notify_one();
	if (state->options.audioEnabled && state->mode != PlayMode::REALTIME)
		state->info.mediaSeconds = state->frames[presented].seconds;
	return {ReadStatus::FrameReady, skipped};
}

const VideoDecodeWorker::Frame* VideoDecodeWorker::presentedFrame() const
{
	return presented < 0 ? nullptr : &state->frames[presented];
}

AsyncVideoSnapshot VideoDecodeWorker::snapshot() const
{
	std::lock_guard lock(state->mutex);
	auto info = state->info;
	info.error = state->error;
#if CC_VIDEO_NATIVE_OUTPUT && (defined(__APPLE__) || defined(_WIN32))
	// Keep the worker's native-queue scheduling independent of the reported
	// decode status. A seek invalidates the old frame even while it stays visible.
	info.hardwareVideo = false;
	if (presented >= 0 && state->presentedGeneration == state->generation &&
		!info.softwareFallback && !state->fallbackRequested &&
		!state->stop && info.error == AsyncVideoError::None)
	{
		const auto& image = state->frames[presented].nativeImage;
		info.hardwareVideo = image && image->hardwareDecoded && !image->pool->failed;
	}
#elif CC_VIDEO_LINUX_READBACK
	info.hardwareVideo = presented >= 0 && state->presentedGeneration == state->generation &&
		!state->stop && info.error == AsyncVideoError::None && state->frames[presented].hardwareDecoded;
#endif
	// A paused or blocked worker need not wake up on a focus transition.
	if (state->options.audioEnabled)
		info.audioSuspended = AudioEngine::isSuspended();
	info.generation = state->generation;
	info.bufferedFrames = state->ready.size();
	if (state->stop)
		info.state = state->finished->load() ? AsyncVideoState::Closed : AsyncVideoState::Closing;
	else if (info.error != AsyncVideoError::None)
		info.state = AsyncVideoState::Failed;
	else if (state->opened && info.state == AsyncVideoState::Opening)
		info.state = AsyncVideoState::Ready;
	return info;
}

void VideoDecodeWorker::run(State& state, StreamPtr source)
{
	if (state.options.audioEnabled)
		runWithAudio(state, std::move(source));
	else
		runSilent(state, std::move(source));
}

void VideoDecodeWorker::runSilent(State& state, StreamPtr source)
{
	cc::IntrusivePtr decoder{new Decoder()};
	if (state.stop)
		return;
	if (!decoder->openInput(std::move(source), nullptr, false, &state.stop, &state.options))
	{
		std::lock_guard lock(state.mutex);
		state.error = AsyncVideoError::Open;
		return;
	}
	if (state.stop)
		return;

	const int capacity = decoder->hardwareQueueCapacity();
	bool gpu = decoder->hasHardwareDecoder();
#if defined(_WIN32)
	const int directSlots = decoder->usesHardwareReadback() ? 0 : capacity;
#else
	const int directSlots = capacity;
#endif
#if CC_VIDEO_DMABUF
	bool sharing = directSlots != 0;
#endif
	const size_t width = decoder->rawWidth;
	const size_t height = decoder->rawHeight;
	const auto software = softwareQueue(width, height, state.options.softwareQueueDepth);
	if (!width || !height || (!directSlots && !software.slots))
	{
		std::lock_guard lock(state.mutex);
		state.error = AsyncVideoError::FrameBudget;
		return;
	}
	decoder->targetSize = Size(static_cast<float>(width), static_cast<float>(height));
	const auto duration = decoder->getContainerDuration();
	const auto audioTracks = decoder->countContainerAudioTracks();
	std::unique_lock lock(state.mutex);
	state.configureQueue(directSlots, software);
	state.info.width = static_cast<int>(width);
	state.info.height = static_cast<int>(height);
	state.info.duration = duration;
	state.info.audioTracks = audioTracks;
	state.frameRate = decoder->getVideoFrameRateForPlayer();
	state.info.hardwareVideo = gpu || decoder->isVideoDecoderHardware();
	state.opened = true;

	uint64_t generation = 0;
	bool decodeFailed = false;
	for (;;)
	{
		state.changed.wait(lock, [&] {
			return state.stop || state.pendingSeek ||
				(state.error == AsyncVideoError::None && ((gpu && (decodeFailed || state.fallbackRequested)) ||
					(!state.eof && state.freeSlot() >= 0)));
		});
		if (state.stop)
			break;
		const bool recover = gpu && (decodeFailed || state.fallbackRequested);
		if (state.pendingSeek || recover)
		{
			const auto request = state.pendingSeek;
			state.pendingSeek.reset();
			decodeFailed = false;
			if (request)
				generation = request->generation;
			if (recover && !software.slots)
			{
				state.error = AsyncVideoError::FrameBudget;
				continue;
			}
			const auto failedSeconds = state.fallbackRequested ? state.fallbackSeconds : -1.0;
			const auto failedIndex = state.fallbackRequested ? state.fallbackIndex : -1;
			if (recover)
				state.eof = false;
			lock.unlock();
			bool landed;
			if (request)
			{
				double actual;
				const auto seek = [&] { return request->frame ? decoder->seek(*request->frame) :
					decoder->seekTime(request->seconds, actual); };
				landed = (!recover || decoder->switchToSoftwareVideo()) && seek();
				if (!landed && !recover && gpu && decoder->readError && software.slots && !state.stop)
					landed = decoder->switchToSoftwareVideo() && seek();
			}
			else
				landed = decoder->recoverSoftwareVideo(failedSeconds, failedIndex);
			lock.lock();
			if (gpu && !decoder->hasHardwareDecoder())
			{
				gpu = false;
				state.beginSoftware(software);
			}
			if (state.generation != generation || state.stop)
				continue;
			if (!landed)
				state.error = request ? AsyncVideoError::Seek : AsyncVideoError::Decode;
			else
				state.info.state = AsyncVideoState::Ready;
			continue;
		}

		const auto slot = state.freeSlot();
		state.used[slot] = true;
		auto& frame = state.frames[slot];
		lock.unlock();
		size_t allocated = 0;
		auto result = decoder->fillPendingFrame();
		if (result == Decoder::ReadResult::FrameReady && !state.stop)
		{
#if CC_VIDEO_DMABUF
			if (gpu && !sharing && capacity && decoder->pendingDuration > 0.0 &&
				duration > decoder->pendingTime + 2 * decoder->pendingDuration)
			{
				lock.lock();
				if (state.generation == generation && state.presentedGeneration == generation &&
					state.mode == PlayMode::REALTIME && state.playbackActive &&
					decoder->pendingTime + decoder->pendingDuration < state.info.mediaSeconds)
				{
					decoder->consumePendingFrame();
					state.releaseSlot(slot);
					++state.info.skippedFrames;
					continue;
				}
				lock.unlock();
			}
			if (gpu && sharing)
			{
				frame.nativeImage = decoder->shareVideo();
				if (!frame.nativeImage)
				{
					VWARN("DMA-BUF import unavailable, using frame readback");
					sharing = false;
					lock.lock();
					state.beginReadback(slot, software);
					continue;
				}
				frame.hardwareDecoded = true;
			}
			else
#elif CC_VIDEO_NATIVE_OUTPUT
			if (gpu)
			{
				result = decoder->acquireNativeImage(frame.nativeImage, state.stop);
				if (result == Decoder::ReadResult::FrameReady && !state.finishNative(frame, software, allocated))
					result = Decoder::ReadResult::Error;
			}
			else
#endif
			{
				auto write = state.beginWrite(frame, software.bytes);
				allocated = write.allocated;
				uint8_t* data[] = {write.pixels, nullptr, nullptr, nullptr};
				const int stride[] = {static_cast<int>(width * 4), 0, 0, 0};
				result = decoder->convertPendingFrame(data, stride);
#if CC_VIDEO_LINUX_READBACK
				frame.hardwareDecoded = decoder->isVideoDecoderHardware();
#endif
			}
			frame.index = decoder->tell();
			frame.seconds = decoder->getFrameTime();
			frame.duration = decoder->getFrameDuration();
		}
		lock.lock();
		state.info.allocatedFrameBytes += allocated;
		if (state.generation == generation && !state.stop && !state.fallbackRequested &&
			result == Decoder::ReadResult::FrameReady)
		{
			state.ready.push_back(slot);
			if (!state.info.seekActualSeconds)
				state.info.seekActualSeconds = frame.seconds;
			state.info.state = AsyncVideoState::Ready;
			continue;
		}
		state.releaseSlot(slot);
		if (state.generation != generation || state.stop || state.fallbackRequested)
			continue;
		if (result == Decoder::ReadResult::EndOfStream)
			state.eof = true;
		else if (gpu && result == Decoder::ReadResult::Error)
			decodeFailed = true;
		else
			state.error = AsyncVideoError::Decode;
	}
}

void VideoDecodeWorker::runWithAudio(State& state, StreamPtr source)
{
	VideoAVDecoder decoder;
	const auto failDecoder = [&](uint64_t generation) {
		std::shared_ptr<VideoAudioSink> output;
		{
			std::lock_guard lock(state.mutex);
			if (state.generation != generation || state.stop)
				return;
			if (state.error != AsyncVideoError::FrameBudget)
			{
				state.error = decoder.error() == AsyncVideoError::None ? AsyncVideoError::Decode : decoder.error();
				state.info.errorStage = decoder.errorStage();
				state.info.errorMessage = decoder.errorMessage();
				state.info.backendError = decoder.backendError();
			}
			state.info.audioState = AudioTrackState::Failed;
			state.info.clockValid = false;
			output = state.sink;
		}
		if (output)
			output->setPlaybackAllowed(false);
	};
	if (state.stop || !decoder.open(std::move(source), &state.stop, state.options))
	{
		std::lock_guard lock(state.mutex);
		if (!state.stop)
		{
			state.error = decoder.error() == AsyncVideoError::None ? AsyncVideoError::Open : decoder.error();
			state.info.errorStage = decoder.errorStage();
			state.info.errorMessage = decoder.errorMessage();
			state.info.backendError = decoder.backendError();
			state.info.audioState = AudioTrackState::Failed;
		}
		return;
	}
	const int capacity = decoder.hardwareQueueCapacity();
	bool gpu = decoder.hasHardwareDecoder();
#if defined(_WIN32)
	const int directSlots = decoder.usesHardwareReadback() ? 0 : capacity;
#else
	const int directSlots = capacity;
#endif
#if CC_VIDEO_DMABUF
	bool sharing = directSlots != 0;
#endif
	const auto& metadata = decoder.info();
	const size_t width = static_cast<size_t>(std::max(0, metadata.width));
	const size_t height = static_cast<size_t>(std::max(0, metadata.height));
	const auto software = softwareQueue(width, height, state.options.softwareQueueDepth);
	if (!width || !height || (!directSlots && !software.slots))
	{
		std::lock_guard lock(state.mutex);
		state.error = AsyncVideoError::FrameBudget;
		state.info.errorStage = "video pool";
		state.info.errorMessage = state.options.softwareQueueDepth ? "Invalid RGBA queue dimensions or size overflow" :
			"RGBA pool cannot hold at least two frames within 64 MiB";
		return;
	}
	{
		std::lock_guard lock(state.mutex);
		state.configureQueue(directSlots, software);
		state.frameRate = metadata.frameRate;
		state.holdAudioForVideo = gpu && metadata.audioTracks != 0;
		state.info.width = metadata.width;
		state.info.height = metadata.height;
		state.info.duration = metadata.duration;
		state.info.audioTracks = metadata.audioTracks;
		state.info.selectedAudioStream = metadata.audioStream;
		state.info.audioState = metadata.audioTracks ? AudioTrackState::Preparing : AudioTrackState::NoTrack;
		state.info.hardwareVideo = gpu;
		state.opened = true;
	}

	uint64_t generation = 0;
	double targetSeconds = 0.0;
	uint64_t markedEos = std::numeric_limits<uint64_t>::max();
	uint64_t pictureReady = std::numeric_limits<uint64_t>::max();
	auto lastProgress = AudioInternal::playbackTime();
	auto lastVideoProgress = lastProgress;
	const auto recover = [&](double seconds) {
		if (!gpu || state.stop)
			return false;
		if (!software.slots)
		{
			std::lock_guard lock(state.mutex);
			if (state.generation == generation)
			{
				state.error = AsyncVideoError::FrameBudget;
				state.info.errorStage = "software video pool";
				state.info.errorMessage = state.options.softwareQueueDepth ? "Invalid RGBA queue dimensions or size overflow" :
					"RGBA pool cannot hold at least two frames within 64 MiB";
				state.info.clockValid = false;
			}
			return false;
		}
		if (decoder.hasHardwareDecoder() && !decoder.fallbackToSoftware(seconds))
			return false;
		gpu = false;
		std::lock_guard lock(state.mutex);
		state.beginSoftware(software);
		return true;
	};
	for (;;)
	{
		std::optional<State::Seek> request;
		std::shared_ptr<VideoAudioSink> output;
		PlayMode mode;
		bool active;
		double failedSeconds = -1.0;
		double historyFloor = -1.0;
		float volume;
		bool muted;
		{
			std::lock_guard lock(state.mutex);
			if (state.stop)
				return;
			if (state.pendingSeek)
			{
				request = state.pendingSeek;
				generation = request->generation;
				state.pendingSeek.reset();
			}
			historyFloor = state.historyFloor;
			state.historyFloor = -1.0;
			if (gpu && state.fallbackRequested && (request || state.error == AsyncVideoError::None))
				failedSeconds = state.fallbackSeconds;
			mode = state.mode;
			active = state.playbackActive;
			volume = state.volume;
			muted = state.muted;
			output = state.sink;
		}
		if (gpu && historyFloor >= 0 && !request)
			decoder.discardOldHistory(historyFloor);
		if (failedSeconds >= 0 && !recover(failedSeconds))
		{
			failDecoder(generation);
			continue;
		}
		if (request)
		{
			targetSeconds = request->seconds;
			if (request->frame && *request->frame)
			{
				if (metadata.frameRate <= 0)
				{
					std::lock_guard lock(state.mutex);
					if (state.generation == generation)
					{
						state.error = AsyncVideoError::Seek;
						state.info.errorStage = "seek frame";
						state.info.errorMessage = "Frame seek requires a usable frame-rate estimate";
					}
					continue;
				}
				targetSeconds = *request->frame / metadata.frameRate;
			}
			if (!decoder.seek(targetSeconds, mode == PlayMode::REALTIME) ||
				(gpu && !decoder.hasHardwareDecoder() && !recover(-1.0)))
				failDecoder(generation);
			else
			{
				std::lock_guard lock(state.mutex);
				if (state.generation == generation)
				{
					state.eof = false;
					state.error = AsyncVideoError::None;
					state.info.errorStage.clear();
					state.info.errorMessage.clear();
					state.info.backendError = 0;
					state.info.seekTargetSeconds = targetSeconds;
					state.info.seekActualSeconds.reset();
					state.info.mediaSeconds = targetSeconds;
					state.info.videoEnded = state.info.audioEnded = false;
					state.info.clockValid = false;
					state.info.audioState = !metadata.audioTracks ? AudioTrackState::NoTrack :
						mode == PlayMode::REALTIME ? AudioTrackState::Preparing : AudioTrackState::Disabled;
				}
			}
			markedEos = std::numeric_limits<uint64_t>::max();
			lastProgress = lastVideoProgress = AudioInternal::playbackTime();
			continue;
		}

		{
			std::unique_lock lock(state.mutex);
			if (state.generation != generation)
				continue;
			if (state.error != AsyncVideoError::None)
			{
				state.changed.wait(lock, [&] { return state.stop || state.pendingSeek; });
				continue;
			}
		}

		const bool realtime = mode == PlayMode::REALTIME;
		const bool suspended = AudioEngine::isSuspended();
		VideoAudioSink::Snapshot audio;
		if (output && realtime)
		{
			audio = output->snapshot();
			if (audio.failed)
			{
				output->setPlaybackAllowed(false);
				std::lock_guard lock(state.mutex);
				if (state.generation == generation)
				{
					state.error = AsyncVideoError::AudioOutput;
					state.info.errorStage = "audio output";
					state.info.backendError = audio.errorCode;
					state.info.errorMessage = audio.error;
					state.info.audioState = AudioTrackState::Failed;
					state.info.clockValid = false;
				}
				continue;
			}
			if (audio.deviceChanged)
			{
				uint64_t recovery = 0;
				{
					std::lock_guard lock(state.mutex);
					if (state.generation == generation && !state.pendingSeek)
					{
						recovery = ++state.generation;
						state.clearReady();
						state.pendingSeek = State::Seek{recovery, audio.mediaSeconds, {}};
						state.info.mediaSeconds = audio.mediaSeconds;
						state.info.clockValid = false;
						state.info.state = AsyncVideoState::Buffering;
						state.monotonic = state.monotonicAdvancing = false;
					}
				}
				if (recovery)
					output->reset(recovery, audio.mediaSeconds, gpu);
				continue;
			}
		}

		bool clockValid = false;
		bool prefetchPair = false;
		double mediaSeconds = targetSeconds;
		int freeSlot;
		{
			std::lock_guard lock(state.mutex);
			if (state.generation != generation || state.pendingSeek)
				continue;
			state.info.audioSuspended = suspended || audio.suspended;
			if (realtime)
			{
				const bool monotonic = !metadata.audioTracks || decoder.audioEnded() && (!output || audio.ended);
				if (monotonic)
				{
					if (!state.monotonic)
					{
						state.info.mediaSeconds = output ? audio.mediaSeconds : targetSeconds;
						state.monotonicStamp = AudioInternal::playbackTime();
						// No audio track: exclude Surface startup from the media clock.
						// A genuine audio tail must keep advancing immediately.
						state.monotonic = !gpu || metadata.audioTracks ||
							state.info.seekActualSeconds.has_value() || decoder.videoEnded();
					}
					state.updateMonotonic();
					state.monotonicAdvancing = state.monotonic && state.playbackActive;
					state.info.clock = MediaClock::Monotonic;
					state.info.clockValid = state.monotonic;
					state.info.latencyValid = false;
					state.info.outputLatencySeconds.reset();
					state.info.bufferedAudioSeconds = 0.0;
					state.info.audioEnded = true;
					state.info.audioState = metadata.audioTracks ? AudioTrackState::Ended : AudioTrackState::NoTrack;
				}
				else if (output && audio.generation == generation)
				{
					// A tick can sample the sink after this worker took its snapshot.
					state.info.mediaSeconds = std::max(state.info.mediaSeconds, audio.mediaSeconds);
					state.info.clock = audio.latencyValid ? MediaClock::AudioCalibrated : MediaClock::AudioUncalibrated;
					state.info.clockValid = audio.clockValid;
					state.info.latencyValid = audio.latencyValid;
					state.info.outputLatencySeconds = audio.outputLatencySeconds;
					state.info.deviceGeneration = audio.deviceGeneration;
					state.info.audioUnderruns = audio.underruns;
					state.info.bufferedAudioSeconds = static_cast<double>(audio.bufferedFrames + decoder.audio().frames) / VideoAudioSink::SampleRate;
					state.info.audioState = audio.submittedFrames ? AudioTrackState::Active : AudioTrackState::Preparing;
					state.info.audioEnded = false;
				}
			}
			else
			{
				state.info.clock = MediaClock::Scheduler;
				state.info.clockValid = true;
				state.info.latencyValid = false;
				state.info.outputLatencySeconds.reset();
				state.info.bufferedAudioSeconds = 0.0;
				state.info.audioState = metadata.audioTracks ? AudioTrackState::Disabled : AudioTrackState::NoTrack;
			}
			mediaSeconds = state.info.mediaSeconds;
			clockValid = state.info.clockValid;
			// The first take() after a seek requests the exact landing frame.
			// A short Surface frame may already be late when audio starts.
			// Preserve it until the renderer takes it, even under slot pressure.
			const bool canDrop = realtime && clockValid && (!gpu || state.presentedGeneration == generation);
			if (canDrop)
				while (state.ready.size() > 1 && superseded(state.frames[state.ready.front()],
					state.frames[state.ready[1]].seconds, mediaSeconds))
				{
					state.releaseSlot(state.ready.front());
					state.ready.pop_front();
					++state.info.skippedFrames;
				}
#if CC_VIDEO_VT
			prefetchPair = !gpu && metadata.vp9Alpha && state.slots == 2;
#endif
			// A pending software pair or Linux surface still needs conversion.
			// Never discard the only displayable frame for it.
			if (canDrop && ((!CC_VIDEO_LINUX_READBACK && !prefetchPair) || state.ready.size() > 1) &&
				state.freeSlot() < 0 && decoder.hasVideo() &&
				!state.ready.empty() && superseded(state.frames[state.ready.front()], decoder.video().seconds, mediaSeconds))
			{
				state.releaseSlot(state.ready.front());
				state.ready.pop_front();
				++state.info.skippedFrames;
			}
			freeSlot = state.freeSlot();
		}

		bool progress = false;
		if (realtime && decoder.audio().frames)
		{
			if (!output)
			{
				auto candidate = std::make_shared<VideoAudioSink>();
				std::lock_guard control(state.outputControl);
				{
					std::lock_guard lock(state.mutex);
					if (state.generation != generation || state.stop || state.mode != PlayMode::REALTIME)
						continue;
					state.sink = candidate;
					output = candidate;
					active = state.playbackActive;
					volume = state.volume;
					muted = state.muted;
				}
				output->reset(generation, targetSeconds, gpu);
				output->setGain(volume, muted);
				if (pictureReady == generation)
					output->pictureReady(generation);
				output->setPlaybackAllowed(active);
				audio = output->snapshot();
			}
			const auto chunk = decoder.audio();
			const auto result = output->submit(generation, chunk.samples, chunk.frames);
			if (result == VideoAudioSink::SubmitResult::Accepted)
			{
				decoder.consumeAudio();
				progress = true;
			}
			else if (result == VideoAudioSink::SubmitResult::Error)
				continue; // snapshot supplies the detailed output failure.
			else if (result == VideoAudioSink::SubmitResult::StaleGeneration ||
				result == VideoAudioSink::SubmitResult::DeviceChanged || result == VideoAudioSink::SubmitResult::Closed)
				continue;
		}

		if (decoder.hasVideo() && active && realtime && clockValid &&
			decoder.video().duration > 0 &&
			decoder.video().seconds < mediaSeconds &&
			metadata.duration > decoder.video().seconds + 2 * decoder.video().duration)
		{
			// Keep decoding references but skip readback and conversion for
			// expired pictures. Never skip the first landing after a seek.
			std::lock_guard lock(state.mutex);
			bool catchUp = !gpu && state.info.softwareFallback &&
				decoder.video().seconds + decoder.video().duration < mediaSeconds;
			if (prefetchPair && state.presentedGeneration == generation)
			{
				const auto pending = decoder.video();
				catchUp = pending.seconds + pending.duration + 0.5 * renderInterval(pending.duration) < mediaSeconds;
			}
#if CC_VIDEO_LINUX_READBACK
			if (gpu && state.presentedGeneration == generation)
			{
				// With a third slot, tolerate a late tick while the next frame is
				// queued. A two-slot pool must also budget the pending readback.
				const auto pending = decoder.video();
				const double grace = state.slots > 2 ? pending.duration + 0.5 * renderInterval(pending.duration)
					: 0.5 * pending.duration;
				catchUp = pending.seconds + grace < mediaSeconds;
			}
#endif
			if (state.generation == generation && catchUp && state.info.seekActualSeconds)
			{
				decoder.consumeVideo();
				++state.info.skippedFrames;
				progress = true;
			}
		}
		if (decoder.hasVideo() && freeSlot >= 0)
		{
			{
				std::lock_guard lock(state.mutex);
				if (state.generation != generation || state.stop)
					continue;
				state.used[freeSlot] = true;
			}
			auto& frame = state.frames[freeSlot];
			const auto video = decoder.video();
			size_t allocated = 0;
			bool converted;
#if CC_VIDEO_DMABUF
			if (gpu && sharing)
			{
				frame.nativeImage = decoder.shareVideo();
				if (!frame.nativeImage)
				{
					VWARN("DMA-BUF import unavailable, using frame readback");
					sharing = false;
					std::lock_guard lock(state.mutex);
					state.beginReadback(freeSlot, software);
					continue;
				}
				frame.hardwareDecoded = true;
				converted = true;
			}
			else
#endif
			if (gpu && decoder.nativeImage())
			{
				frame.nativeImage = decoder.nativeImage();
				converted = state.finishNative(frame, software, allocated);
			}
			else
			{
				auto write = state.beginWrite(frame, software.bytes);
				allocated = write.allocated;
				converted = decoder.convertVideo(write.pixels, static_cast<int>(width * 4));
#if CC_VIDEO_LINUX_READBACK
				frame.hardwareDecoded = decoder.deliveredHardware();
#endif
			}
			frame.index = video.index;
			frame.seconds = video.seconds;
			frame.duration = video.duration;
#if CC_VIDEO_VT
			frame.vp9Alpha = metadata.vp9Alpha;
#endif
			decoder.consumeVideo();
			{
				std::lock_guard lock(state.mutex);
				state.info.allocatedFrameBytes += allocated;
				if (converted && state.generation == generation && !state.stop && !state.fallbackRequested)
				{
					state.ready.push_back(freeSlot);
					if (!state.info.seekActualSeconds)
						state.info.seekActualSeconds = video.seconds;
				}
				else
					state.releaseSlot(freeSlot);
				freeSlot = state.freeSlot();
			}
			if (!converted)
			{
				if (decoder.canRecoverVideo() && recover(video.seconds))
					continue;
				failDecoder(generation);
				continue;
			}
			if (realtime && pictureReady != generation)
			{
				pictureReady = generation;
				if (output)
					output->pictureReady(generation);
			}
			progress = true;
			lastVideoProgress = AudioInternal::playbackTime();
		}

		if (output && realtime)
			audio = output->snapshot();
		// One not-yet-submitted chunk shares the same 200 ms allowance as AL.
		const bool wantAudio = realtime && active &&
			(!output || audio.bufferedFrames <= VideoAudioSink::BudgetFrames - VideoAudioSink::ChunkFrames);
		// Keep one decoder output pending while all presentation slots are
		// occupied. At 4K the automatic RGBA pool has just two slots. Decode
		// the VP9 pair ahead of the next upload without allocating a third.
		const bool prefetch = (gpu || prefetchPair) && realtime && active;
		const auto result = decoder.step(freeSlot >= 0 || prefetch, wantAudio);
		if (result == VideoAVDecoder::Step::Error)
		{
			// A render failure may refer to an earlier output than the
			// codec failure reported in this same step.
			{
				std::lock_guard lock(state.mutex);
				if (state.fallbackRequested && state.generation == generation)
					failedSeconds = state.fallbackSeconds;
			}
			if (decoder.canRecoverVideo() && recover(failedSeconds))
				continue;
			failDecoder(generation);
			continue;
		}
		progress = progress || result == VideoAVDecoder::Step::Progress;
		if (decoder.hasVideo())
			lastVideoProgress = AudioInternal::playbackTime();
		if (realtime && output && decoder.audioEnded() && markedEos != generation)
		{
			output->markEndOfStream(generation);
			markedEos = generation;
			progress = true;
		}
		const auto now = AudioInternal::playbackTime();
		{
			std::unique_lock lock(state.mutex);
			// close() may have notified while decoder.step() ran unlocked.
			// Recheck before publishing state or sleeping on an inactive clock.
			if (state.stop)
				return;
			if (state.generation != generation)
				continue;
			state.eof = decoder.videoEnded();
			state.info.videoEnded = decoder.videoEnded();
			state.info.videoEndSeconds = decoder.videoEndSeconds();
			state.info.bufferedPacketBytes = decoder.packetBytes();
			state.info.recoveryPacketBytes = decoder.historyBytes();
			state.info.bufferedPackets = decoder.packetCount();
			state.info.timestampEstimated = decoder.timestampEstimated();
			state.info.timestampGapFrames = decoder.gapFrames();
			state.info.timestampOverlapFrames = decoder.overlapFrames();
			const bool preparing = realtime && metadata.audioTracks && !state.info.audioEnded &&
				(!output || audio.buffering || !audio.clockValid);
			if (state.info.state != AsyncVideoState::Seeking || state.info.seekActualSeconds || state.eof)
				state.info.state = preparing ? AsyncVideoState::Buffering : AsyncVideoState::Ready;
			const bool waitingForFutureVideo = decoder.hasVideo() && decoder.video().seconds > mediaSeconds ||
				!state.ready.empty() && state.frames[state.ready.back()].seconds > mediaSeconds ||
				mediaSeconds <= decoder.videoEndSeconds();
			if (progress || !state.playbackActive || state.info.audioSuspended)
				lastProgress = now;
			// A full packet queue can be temporary while already submitted audio
			// advances the clock and releases a future video output. Fail only when
			// neither clock progress nor existing due output can break the impasse.
			const bool audioCanAdvance = state.monotonic || output &&
				(audio.bufferedFrames || audio.clockValid &&
					audio.mediaSeconds < targetSeconds + static_cast<double>(audio.submittedFrames) / VideoAudioSink::SampleRate);
			const bool dueVideoCanConsume = clockValid && !state.ready.empty() &&
				state.frames[state.ready.front()].seconds <= mediaSeconds;
			if (decoder.packetBudgetBlocked() && state.playbackActive && !state.info.audioSuspended &&
				!audioCanAdvance && !dueVideoCanConsume)
			{
				state.error = AsyncVideoError::BufferBudget;
				state.info.errorStage = "demux budget";
				state.info.errorMessage = "Shared compressed packet budget exhausted without consumable output";
				state.info.clockValid = false;
				lock.unlock();
				if (output)
					output->setPlaybackAllowed(false);
				continue;
			}
			const bool stalledInput = result == VideoAVDecoder::Step::NeedInput && now - lastProgress >= std::chrono::seconds(5);
			const bool stalledAudio = realtime && state.playbackActive && !state.info.audioSuspended && output &&
				audio.buffering && !decoder.audioEnded() && now - lastProgress >= std::chrono::seconds(5);
			const bool stalledVideo = realtime && state.playbackActive && !state.info.audioSuspended && !decoder.videoEnded() &&
				!waitingForFutureVideo && now - lastVideoProgress >= std::chrono::seconds(5);
			if (gpu && stalledVideo && !stalledInput && !stalledAudio)
			{
				lock.unlock();
				if (!recover(-1.0))
					failDecoder(generation);
				lastProgress = lastVideoProgress = AudioInternal::playbackTime();
				continue;
			}
			if (stalledInput || stalledAudio || stalledVideo)
			{
				state.error = AsyncVideoError::Decode;
				state.info.errorStage = stalledVideo ? "video starvation" : "input starvation";
				state.info.errorMessage = "No effective media progress for five seconds";
				state.info.clockValid = false;
				lock.unlock();
				if (output)
					output->setPlaybackAllowed(false);
				continue;
			}
			if (!progress)
			{
				// Active clocks and AudioPool recycling are sampled independently of
				// main-thread drawing. Paused full queues sleep until a control/take.
				if (decoder.waitingForImage())
					state.changed.wait_for(lock, std::chrono::microseconds(300));
				else if (state.playbackActive && realtime || result == VideoAVDecoder::Step::NeedInput)
					state.changed.wait_for(lock, std::chrono::milliseconds(5));
				else
					state.changed.wait(lock, [&] {
						return state.stop || state.fallbackRequested || state.generation != generation || state.mode != mode ||
							state.playbackActive != active || (freeSlot < 0 && state.freeSlot() >= 0);
					});
			}
		}
	}
}
