#include "VideoPlayer.h"
#if (defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE) || CC_VIDEO_DMABUF
#include "apple/VTShader.h"
#elif defined(__ANDROID__) && CC_VIDEO_NATIVE_OUTPUT
#include "android/AhbShader.h"
#endif
#if (defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE) || CC_VIDEO_DMABUF || (defined(__ANDROID__) && CC_VIDEO_NATIVE_OUTPUT)
#include "renderer/ccShaders.h"
#include "renderer/backend/ProgramState.h"
#endif
#include "NativeFrame.h"
#include "VideoCommon.h"
#include "VideoDecoder.h"
#include "VideoPlayback.h"
#include "base/RefPtr.h"
#include "io/core/FileStream.h"
#include "renderer/backend/Device.h"

using namespace video;

namespace
{
	constexpr auto playbackKey = "video.playback";
	constexpr auto removalKey = "video.remove";
}

cc::IntrusivePtr<Player> Player::create(const std::string& path)
{
	return createWithDecoder(Decoder::create(path).get());
}

cc::IntrusivePtr<Player> Player::createFromStream(cc::io::StreamPtr source)
{
	using namespace cc::io;
	if (!source || !hasCapability(source->capabilities(), Capability::Seek))
		return nullptr;
	return createWithDecoder(Decoder::createFromStream(std::move(source)).get());
}

cc::IntrusivePtr<Player> Player::createAsync(std::string path, const PlaybackOptions& options)
{
	auto source = cc::io::FileStream::open(path);
	if (!source)
		return nullptr;
	return createAsync(std::move(source.value), {}, options);
}

cc::IntrusivePtr<Player> Player::createAsync(cc::io::StreamPtr source, std::function<void()> cancel)
{
	return createAsync(std::move(source), std::move(cancel), PlaybackOptions{});
}

cc::IntrusivePtr<Player> Player::createAsync(cc::io::StreamPtr source, std::function<void()> cancel,
	const PlaybackOptions& options)
{
	cc::IntrusivePtr player{new (std::nothrow) Player()};
	if (!player)
		return nullptr;
	player->playback = VideoPlayback::createAsync(std::move(source), std::move(cancel), options);
	if (!player->playback || !player->init())
	{
		return nullptr;
	}

	player->playback->setSceneActive(player->isRunning());
	player->syncPlaybackSchedule();
	return player;
}

cc::IntrusivePtr<Player> Player::createWithDecoder(Decoder* source)
{
	if (!source)
		return nullptr;
	cc::IntrusivePtr ret{new (std::nothrow) Player()};
	if (ret && ret->initPlayback(source))
	{
		return ret;
	}
	return nullptr;
}

Player::Player() = default;
Player::~Player() = default;

Decoder* Player::getDecoder() const
{
	return playback ? playback->getDecoder() : nullptr;
}

std::optional<AsyncVideoSnapshot> Player::getAsyncSnapshot() const
{
	return playback ? playback->getAsyncSnapshot() : std::nullopt;
}

void Player::closeAsync()
{
	if (playback && !getDecoder())
	{
		playback->closeAsync();
		unschedule(removalKey);
		syncPlaybackSchedule();
	}
}

bool Player::initPlayback(Decoder* source)
{
	playback = VideoPlayback::create(source);
	if (!playback)
		return false;
	if (!initVideoTexture(getFrameSize(), false))
		return false;
	if (auto frame = playback->getFrame())
		presentFrame(frame);
	return true;
}

bool Player::initVideoTexture(const cc::Size& size, bool replace)
{
	cc::IntrusivePtr texture{new (std::nothrow) cc::Texture2D()};
	if (!texture)
		return false;
	cc::backend::TextureDescriptor desc;
	desc.width = size.width;
	desc.height = size.height;
	desc.textureUsage = cc::TextureUsage::WRITE;
	desc.textureFormat = cc::backend::PixelFormat::RGBA8888;
#ifdef CC_VERSION
	texture->updateTextureDescriptor(desc);
#else
	cc::IntrusivePtr<cc::backend::TextureBackend> tex{cc::backend::Device::getInstance()->newTexture(desc), cc::adopt_ref};
	texture->initWithBackendTexture(tex);
#endif // CC_VERSION
	if (replace)
	{
		setTexture(texture.get());
		setTextureRect(cc::Rect(cc::Vec2::ZERO, texture->getContentSize()));
	}
	else if (!initWithTexture(texture.get()))
		return false;
	setContentSize(size);
	return true;
}

void Player::startPlayback()
{
	applyPlaybackUpdate(playback->start());
}

void Player::stopPlayback()
{
	applyPlaybackUpdate(playback->stop());
}

void Player::pausePlayback()
{
	playback->pause();
	syncPlaybackSchedule();
}

void Player::resumePlayback()
{
	playback->resume();
	syncPlaybackSchedule();
}

void Player::seekFrame(uint32_t frame)
{
	applyPlaybackUpdate(playback->seekFrame(frame));
}

bool Player::seekTime(double seconds)
{
	if (!playback->seekTime(seconds))
		return false;
	if (getDecoder() && playback->getFrame())
		applyPlaybackUpdate(PlaybackUpdate::FrameReady);
	else
	{
		unschedule(removalKey);
		syncPlaybackSchedule();
	}
	return true;
}

void Player::setAudioVolume(float volume)
{
	playback->setAudioVolume(volume);
}

float Player::getAudioVolume() const
{
	return playback->getAudioVolume();
}

void Player::setAudioMuted(bool muted)
{
	playback->setAudioMuted(muted);
}

bool Player::isAudioMuted() const
{
	return playback->isAudioMuted();
}

void Player::advance(double seconds)
{
	applyPlaybackUpdate(playback->advance(seconds));
}

void Player::advanceFrame()
{
	applyPlaybackUpdate(playback->advanceFrame());
}

void Player::setPlayMode(PlayMode mode)
{
	playback->setMode(mode);
	syncPlaybackSchedule();
}

void Player::setStep(double seconds)
{
	playback->setStep(seconds);
}

void Player::cleanup()
{
	cc::Sprite::cleanup();
	if (playback)
	{
		if (getDecoder())
			playback->cancelAutomaticPlayback();
		else
			playback->closeAsync();
	}
}

void Player::onEnter()
{
	cc::Sprite::onEnter();
	if (playback)
		syncPlaybackSchedule();
}

void Player::onExit()
{
	if (playback)
		playback->setSceneActive(false);
	cc::Sprite::onExit();
}

void Player::syncPlaybackSchedule()
{
	if (!playback->needsTick())
	{
		unschedule(playbackKey);
		return;
	}
	if (!isScheduled(playbackKey))
	{
		schedule([this](float dt)
		{
			if (isRunning() && (!getDecoder() || playback->getState() == VideoPlayback::State::Playing))
			{
				// Scene entry may precede the first render tick by hundreds of ms.
				// Keep prefetching, but do not let the device clock skip the opening.
				playback->setSceneActive(true);
				applyPlaybackUpdate(playback->tick(dt));
			}
		}, playbackKey);
	}
}

void Player::applyPlaybackUpdate(PlaybackUpdate update)
{
	cc::IntrusivePtr<Player> keepAlive(this);
	if (update == PlaybackUpdate::FrameReady)
	{
		unschedule(removalKey);
		if (presentFrame(playback->getFrame()))
			playback->onFramePresented();
#if CC_VIDEO_NATIVE_OUTPUT
		else if (auto image = playback->nativeImage())
		{
			// Request recovery without replacing the last usable Sprite image.
			image->pool->failed = true;
			playback->retryPresentation();
		}
#endif
		else
			playback->closeAsync(AsyncVideoError::Present);
	}
	else if (update == PlaybackUpdate::Ended)
	{
		finishPlayback();
	}
	syncPlaybackSchedule();
}

void Player::finishPlayback()
{
	const auto generation = playback->getGeneration();
	auto callback = videoEndCallback;
	if (callback)
		callback();
	if (autoRemove && getParent() && playback->endedAt(generation))
	{
		// A manual advance may run during scene traversal. Defer removal.
		scheduleOnce([this, generation](float)
		{
			if (autoRemove && playback->endedAt(generation))
				removeFromParentAndCleanup(true);
		}, 0, removalKey);
	}
}

cc::Size Player::getFrameSize() const
{
	if (const auto decoder = getDecoder())
		return decoder->getVideoTargetSize();
	const auto async = getAsyncSnapshot();
	return {static_cast<float>(async->width), static_cast<float>(async->height)};
}

#if defined(__ANDROID__)
void Player::setTextureCoords(const cc::Rect& rect, cc::V3F_C4B_T2F_Quad* quad)
{
	cc::Sprite::setTextureCoords(rect, quad);
	if (!nativeBinding)
		return;
	// Keep Sprite coordinates relative to the visible image, including when
	// a flip or a sub-rectangle causes Sprite to regenerate the quad.
	for (auto* vertex : {&quad->bl, &quad->br, &quad->tl, &quad->tr})
	{
		auto& uv = vertex->texCoords;
		uv.u = androidUV.origin.x + uv.u * androidUV.size.width;
		uv.v = androidUV.origin.y + uv.v * androidUV.size.height;
	}
}
#endif

bool Player::presentFrame(const uint8_t* pixels)
{
	const auto decoder = getDecoder();
	const auto size = getFrameSize();
#if (defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE) || CC_VIDEO_DMABUF
	if (!decoder)
	{
		if (const auto image = playback->nativeImage())
		{
			auto* device = cc::backend::Device::getInstance();
			std::string_view fragment = vt::fragment;
			bool rebuild = !chroma;
#if CC_VIDEO_DMABUF
			// A tagged stream may omit the mask on individual pictures.
			// The opaque shader leaves those pictures independent of earlier masks.
			const bool masked = bool(image->alphaMapping);
			if (masked) fragment = vt::alphaFragment();
			rebuild = rebuild || masked != bool(alphaPlane);
#endif
			if (rebuild)
			{
				cc::IntrusivePtr program{device->newProgram(cc::positionTextureColor_vert, fragment), cc::adopt_ref};
				if (!program) return false;
				cc::backend::TextureDescriptor desc;
				desc.width = static_cast<uint32_t>(size.width);
				desc.height = static_cast<uint32_t>(size.height);
				desc.textureUsage = cc::TextureUsage::WRITE;
				cc::IntrusivePtr next{new cc::Texture2D()};
				next->updateTextureDescriptor(desc);
				desc.width = desc.height = 1;
				cc::IntrusivePtr uv{device->newTexture(desc), cc::adopt_ref};
				// Publish all planes together before replacing the Sprite's program.
#if CC_VIDEO_DMABUF
				cc::IntrusivePtr mask{masked ? device->newTexture(desc) : nullptr, cc::adopt_ref};
				if (!uv || (masked && !mask) ||
					!native::publish(next->getBackendTexture(), uv.get(), image, mask.get())) return false;
				alphaPlane = std::move(mask);
#else
				if (!uv || !native::publish(next->getBackendTexture(), uv.get(), image)) return false;
#endif
				chroma = std::move(uv);
				setTexture(next.get());
				setTextureRect(cc::Rect(cc::Vec2::ZERO, next->getContentSize()));
				setContentSize(size);
				asyncTextureReady = true;
				cc::IntrusivePtr state{new cc::backend::ProgramState(program.get())};
				if (!setProgramState(std::move(state))) return false;
				_programState->setTexture(_programState->getUniformLocation("u_texture1"), 1, chroma.get());
#if CC_VIDEO_DMABUF
				if (alphaPlane)
					_programState->setTexture(_programState->getUniformLocation("u_mask"), 2, alphaPlane.get());
#endif
			}
#if CC_VIDEO_DMABUF
			else if (!native::publish(_texture->getBackendTexture(), chroma.get(), image, alphaPlane.get())) return false;
#else
			else if (!native::publish(_texture->getBackendTexture(), chroma.get(), image)) return false;
#endif
			const bool full = image->color.range == AVCOL_RANGE_JPEG;
			// P010 stores ten significant bits in the high bits of a 16-bit UNorm.
			const float unit = image->tenBit ? 65535.f / 64.f : 255.f;
			const float scale = image->tenBit ? 4.f : 1.f;
			const float span = image->tenBit ? 1023.f : 255.f;
			const float range[] = {
				full ? 0.f : 16.f * scale / unit, unit / (full ? span : 219.f * scale),
				128.f * scale / unit, unit / (full ? span : 224.f * scale)
			};
			const float bt709[] = {1.5748f, -.187324f, -.468124f, 1.8556f};
			const float bt601[] = {1.402f, -.344136f, -.714136f, 1.772f};
			_programState->setUniform(_programState->getUniformLocation("u_range"), range, sizeof(range));
			_programState->setUniform(_programState->getUniformLocation("u_coeff"),
				image->color.matrix == AVCOL_SPC_BT709 ? bt709 : bt601, sizeof(bt709));
			return true;
		}
		if (chroma && pixels)
		{
			if (!initVideoTexture(size, true)) return false;
			setProgramState(cc::backend::ProgramType::POSITION_TEXTURE_COLOR);
			chroma.reset();
#if CC_VIDEO_DMABUF
			alphaPlane.reset();
#endif
		}
	}
#endif
	if (!decoder && !asyncTextureReady)
	{
		asyncTextureReady = initVideoTexture(size, true);
		if (!asyncTextureReady)
			return false;
	}
#if defined(_WIN32) && CC_VIDEO_NATIVE_OUTPUT
	if (!decoder && _texture)
	{
		if (!pixels)
		{
			nativeBinding = true;
			return d3d::publish(_texture->getBackendTexture(), playback->nativeImage());
		}
		// Never upload CPU pixels into an image owned by the video processor.
		if (nativeBinding && !initVideoTexture(size, true))
			return false;
		nativeBinding = false;
	}
#elif defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
	if (!decoder && _texture)
	{
		if (auto frame = playback->nativeImage())
		{
			if (androidAlpha != bool(frame->mask))
			{
				if (frame->mask)
				{
					auto* device = cc::backend::Device::getInstance();
					cc::IntrusivePtr program{device->newProgram(cc::positionTextureColor_vert, ahb::alphaFragment), cc::adopt_ref};
					if (!program) return false;
					cc::IntrusivePtr state{new cc::backend::ProgramState(program.get())};
					if (!setProgramState(std::move(state))) return false;
					// Both bindings refer to one logical video texture. Vulkan
					// supplies the two immutable samplers for this exact pair.
					_programState->setTexture(_programState->getUniformLocation("u_mask"), 1, _texture->getBackendTexture());
				}
				else
					setProgramState(cc::backend::ProgramType::POSITION_TEXTURE_COLOR);
				androidAlpha = bool(frame->mask);
			}
			const cc::Rect uv(static_cast<float>(frame->left) / frame->width,
				static_cast<float>(frame->top) / frame->height,
				size.width / frame->width, size.height / frame->height);
			nativeBinding = true;
			if (!native::publish(_texture->getBackendTexture(), std::move(frame)))
				return false;
			if (!androidUV.equals(uv))
			{
				androidUV = uv;
				updatePoly();
			}
			return true;
		}
		// The external image token is a 1x1 allocation. Never upload a
		// full RGBA frame into it. Replace it only when CPU pixels are ready.
		if (nativeBinding && pixels)
		{
			androidUV = {0, 0, 1, 1};
			if (androidAlpha)
			{
				setProgramState(cc::backend::ProgramType::POSITION_TEXTURE_COLOR);
				androidAlpha = false;
			}
			if (!initVideoTexture(size, true))
				return false;
			nativeBinding = false;
		}
	}
#endif
	if (!_texture || !pixels)
		return false;
	const auto width = _texture->getPixelsWide();
	const auto height = _texture->getPixelsHigh();
	if (size.width != width || size.height != height)
		return false;
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
	if (playback->uploadFrame(_texture->getBackendTexture(), width, height))
	{
		// Match Texture2D::updateWithMipmaps for a full, straight-alpha frame.
		_texture->setMaxS(1.0f);
		_texture->setMaxT(1.0f);
		_texture->setPremultipliedAlpha(false);
		return true;
	}
#endif
#ifdef CC_VERSION
	const auto rgba = !decoder || decoder->getReadFormat() == AV_PIX_FMT_RGBA;
	const size_t dataSize = static_cast<size_t>(width) * height * (rgba ? 4 : 3);
	return _texture->updateWithData(pixels, dataSize,
		rgba ? cc::PixelFormat::RGBA8 : cc::PixelFormat::RGB8,
		cc::PixelFormat::RGBA8888, width, height, false);
#else
	_texture->updateWithData(const_cast<uint8_t*>(pixels), 0, 0, width, height);
	return true;
#endif // CC_VERSION
}

void Player::setVideoEndCallback(const std::function<void()>& func)
{
	videoEndCallback = func;
}

void Player::saveCurrentFrame(const std::string& path)
{
	if (playback->nativeImage() && !playback->getFrame())
	{
		video::logging("saveCurrentFrame requires CPU video output");
		return;
	}
	const auto vbuf = playback->getFrame();
	if (!vbuf)
		return;
	const auto decoder = getDecoder();
	const auto size = getFrameSize();
	const size_t length = static_cast<size_t>(size.width) * static_cast<size_t>(size.height);
	const size_t dataSize = length * 4;
	std::vector<uint8_t> buffer;
	const uint8_t* buf = vbuf;
	if (decoder && decoder->getReadFormat() != AV_PIX_FMT_RGBA)
	{
		buffer.resize(dataSize);
		for (size_t i = 0; i < length; ++i)
		{
			buffer[i * 4] = vbuf[i * 3];
			buffer[i * 4 + 1] = vbuf[i * 3 + 1];
			buffer[i * 4 + 2] = vbuf[i * 3 + 2];
			buffer[i * 4 + 3] = 255;
		}
		buf = buffer.data();
	}
	cc::Image image;
	if (image.initWithRawData(buf, dataSize, size.width, size.height, 32))
		image.saveToFile(path, false);
}
