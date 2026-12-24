#include "cclua_video_texture_auto.hpp"
#include "lua_conversion/lua_conversion.hpp"
#include "scripting/lua-bindings/manual/cclua_video_texture_types.hpp"
#include "video/VideoDecoder.h"
#include "video/VideoPlayMode.h"
#include "video/VideoPlayer.h"

int luaReg_cc_video_texture_videoPlayMode(lua_State* lua_S)
{
	LUA_ENTRY("video");
	LUA_ENUM_DEF("PlayMode");
	LUA_ENUM_ENTRY("STEP", video::PlayMode::STEP);
	LUA_ENUM_ENTRY("REALTIME", video::PlayMode::REALTIME);
	LUA_ENUM_ENTRY("FRAME", video::PlayMode::FRAME);
	LUA_ENUM_ENTRY("MANUAL", video::PlayMode::MANUAL);
	LUA_ENUM_END();
	LUA_ENTRY_END(1);
	return 0;
}
int luaReg_cc_video_texture_videoDecodePolicy(lua_State* lua_S)
{
	LUA_ENTRY("video");
	LUA_ENUM_DEF("DecodePolicy");
	LUA_ENUM_ENTRY("AUTO", video::DecodePolicy::Auto);
	LUA_ENUM_ENTRY("SOFTWARE", video::DecodePolicy::Software);
	LUA_ENUM_END();
	LUA_ENTRY_END(1);
	return 0;
}
int lua_video_Decoder_getAudioBitRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getAudioBitRate");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getAudioBitRate);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getAudioBitRate();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getAudioChannelCount(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getAudioChannelCount");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getAudioChannelCount);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getAudioChannelCount();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getAudioChannelLayoutName(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getAudioChannelLayoutName");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getAudioChannelLayoutName);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getAudioChannelLayoutName();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getAudioDecoderName(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getAudioDecoderName");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getAudioDecoderName);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getAudioFrameCount(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getAudioFrameCount");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getAudioFrameCount);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getAudioFrameCount();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getAudioSampleRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getAudioSampleRate");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getAudioSampleRate);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getAudioSampleRate();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getAudioStreamCount(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getAudioStreamCount");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getAudioStreamCount);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getAudioTimeBase(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getAudioTimeBase");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getAudioTimeBase);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getAudioTimeBase();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getContainerBitRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getContainerBitRate");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getContainerBitRate);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getContainerDuration(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getContainerDuration");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getContainerDuration);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getContainerStartTime(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getContainerStartTime");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getContainerStartTime);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getVideoBitRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoBitRate");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getVideoBitRate);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getVideoBitRate();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getVideoDecoderHardwareFormat(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoDecoderHardwareFormat");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getVideoDecoderHardwareFormat);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getVideoDecoderName(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoDecoderName");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getVideoDecoderName);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getVideoDecoderSoftwareFormat(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoDecoderSoftwareFormat");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getVideoDecoderSoftwareFormat);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getVideoFormat(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoFormat");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getVideoFormat);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getVideoFormat();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getVideoFormatName(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoFormatName");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getVideoFormatName);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getVideoFormatName();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getVideoFrameCount(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoFrameCount");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getVideoFrameCount);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getVideoFrameCount();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getVideoFrameRate(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoFrameRate");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getVideoFrameRate);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getVideoFrameRate();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getVideoSize(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoSize");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getVideoSize);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getVideoSize();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_getVideoStreamCount(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoStreamCount");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getVideoStreamCount);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getVideoTargetSize(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoTargetSize");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getVideoTargetSize);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getVideoTimeBase(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:getVideoTimeBase");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getVideoTimeBase);
	LUA_TRY_INVOKE_R(0, [](const video::Decoder* obj){{return obj->getVideoTimeBase();}});
	LUA_INVOKE_FOOTER("0,1");
}
int lua_video_Decoder_isVideoDecoderHardware(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:isVideoDecoderHardware");
	LUA_TRY_INVOKE_R(0, &video::Decoder::isVideoDecoderHardware);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_tell(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Decoder", "video.Decoder:tell");
	LUA_TRY_INVOKE_R(0, &video::Decoder::tell);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Decoder_getAllDecoderNames(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("video.Decoder", "video.Decoder:getAllDecoderNames");
	LUA_TRY_INVOKE_R(0, &video::Decoder::getAllDecoderNames);
	LUA_SINVOKE_FOOTER("0");
}
int lua_video_Decoder_getPixelFormatName(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("video.Decoder", "video.Decoder:getPixelFormatName");
	LUA_TRY_INVOKE_R(1, &video::Decoder::getPixelFormatName);
	LUA_SINVOKE_FOOTER("1");
}
int lua_video_Decoder_queryDecoderID(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("video.Decoder", "video.Decoder:queryDecoderID");
	LUA_TRY_INVOKE_R(1, &video::Decoder::queryDecoderID);
	LUA_SINVOKE_FOOTER("1");
}
int lua_video_Decoder_queryDecoderLongName(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("video.Decoder", "video.Decoder:queryDecoderLongName");
	LUA_TRY_INVOKE_R(1, &video::Decoder::queryDecoderLongName);
	LUA_SINVOKE_FOOTER("1");
}
int lua_video_Decoder_queryDecoderSupportsHardware(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("video.Decoder", "video.Decoder:queryDecoderSupportsHardware");
	LUA_TRY_INVOKE_R(1, &video::Decoder::queryDecoderSupportsHardware);
	LUA_SINVOKE_FOOTER("1");
}
int lua_video_Decoder_queryDecoderType(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("video.Decoder", "video.Decoder:queryDecoderType");
	LUA_TRY_INVOKE_R(1, &video::Decoder::queryDecoderType);
	LUA_SINVOKE_FOOTER("1");
}
int luaReg_cc_video_texture_videoDecoder(lua_State* lua_S)
{
	LUA_ENTRY("video");
	LUA_CLS_DEF_BASE(video::Decoder, "Decoder", "video.Decoder",
		cc::Ref, "cc.Ref",
		nullptr, nullptr);
	LUA_METHOD("getAudioBitRate", lua_video_Decoder_getAudioBitRate);
	LUA_METHOD("getAudioChannelCount", lua_video_Decoder_getAudioChannelCount);
	LUA_METHOD("getAudioChannelLayoutName", lua_video_Decoder_getAudioChannelLayoutName);
	LUA_METHOD("getAudioDecoderName", lua_video_Decoder_getAudioDecoderName);
	LUA_METHOD("getAudioFrameCount", lua_video_Decoder_getAudioFrameCount);
	LUA_METHOD("getAudioSampleRate", lua_video_Decoder_getAudioSampleRate);
	LUA_METHOD("getAudioStreamCount", lua_video_Decoder_getAudioStreamCount);
	LUA_METHOD("getAudioTimeBase", lua_video_Decoder_getAudioTimeBase);
	LUA_METHOD("getContainerBitRate", lua_video_Decoder_getContainerBitRate);
	LUA_METHOD("getContainerDuration", lua_video_Decoder_getContainerDuration);
	LUA_METHOD("getContainerStartTime", lua_video_Decoder_getContainerStartTime);
	LUA_METHOD("getVideoBitRate", lua_video_Decoder_getVideoBitRate);
	LUA_METHOD("getVideoDecoderHardwareFormat", lua_video_Decoder_getVideoDecoderHardwareFormat);
	LUA_METHOD("getVideoDecoderName", lua_video_Decoder_getVideoDecoderName);
	LUA_METHOD("getVideoDecoderSoftwareFormat", lua_video_Decoder_getVideoDecoderSoftwareFormat);
	LUA_METHOD("getVideoFormat", lua_video_Decoder_getVideoFormat);
	LUA_METHOD("getVideoFormatName", lua_video_Decoder_getVideoFormatName);
	LUA_METHOD("getVideoFrameCount", lua_video_Decoder_getVideoFrameCount);
	LUA_METHOD("getVideoFrameRate", lua_video_Decoder_getVideoFrameRate);
	LUA_METHOD("getVideoSize", lua_video_Decoder_getVideoSize);
	LUA_METHOD("getVideoStreamCount", lua_video_Decoder_getVideoStreamCount);
	LUA_METHOD("getVideoTargetSize", lua_video_Decoder_getVideoTargetSize);
	LUA_METHOD("getVideoTimeBase", lua_video_Decoder_getVideoTimeBase);
	LUA_METHOD("isVideoDecoderHardware", lua_video_Decoder_isVideoDecoderHardware);
	LUA_METHOD("tell", lua_video_Decoder_tell);
	LUA_METHOD("getAllDecoderNames", lua_video_Decoder_getAllDecoderNames);
	LUA_METHOD("getPixelFormatName", lua_video_Decoder_getPixelFormatName);
	LUA_METHOD("queryDecoderID", lua_video_Decoder_queryDecoderID);
	LUA_METHOD("queryDecoderLongName", lua_video_Decoder_queryDecoderLongName);
	LUA_METHOD("queryDecoderSupportsHardware", lua_video_Decoder_queryDecoderSupportsHardware);
	LUA_METHOD("queryDecoderType", lua_video_Decoder_queryDecoderType);
	LUA_CLS_END();
	LUA_ENTRY_END(1);
	return 0;
}
int lua_video_Player_advance(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:advance");
	LUA_TRY_INVOKE(1, &video::Player::advance);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_advanceFrame(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:advanceFrame");
	LUA_TRY_INVOKE(0, &video::Player::advanceFrame);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_closeAsync(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:closeAsync");
	LUA_TRY_INVOKE(0, &video::Player::closeAsync);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_getAsyncSnapshot(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:getAsyncSnapshot");
	LUA_TRY_INVOKE_R(0, &video::Player::getAsyncSnapshot);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_getAudioVolume(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:getAudioVolume");
	LUA_TRY_INVOKE_R(0, &video::Player::getAudioVolume);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_getDecoder(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:getDecoder");
	LUA_TRY_INVOKE_R(0, &video::Player::getDecoder);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_isAudioMuted(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:isAudioMuted");
	LUA_TRY_INVOKE_R(0, &video::Player::isAudioMuted);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_pausePlayback(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:pausePlayback");
	LUA_TRY_INVOKE(0, &video::Player::pausePlayback);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_resumePlayback(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:resumePlayback");
	LUA_TRY_INVOKE(0, &video::Player::resumePlayback);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_saveCurrentFrame(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:saveCurrentFrame");
	LUA_TRY_INVOKE(1, &video::Player::saveCurrentFrame);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_seekFrame(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:seekFrame");
	LUA_TRY_INVOKE(1, &video::Player::seekFrame);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_seekTime(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:seekTime");
	LUA_TRY_INVOKE_R(1, &video::Player::seekTime);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_setAudioMuted(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:setAudioMuted");
	LUA_TRY_INVOKE(1, &video::Player::setAudioMuted);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_setAudioVolume(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:setAudioVolume");
	LUA_TRY_INVOKE(1, &video::Player::setAudioVolume);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_setAutoRemove(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:setAutoRemove");
	LUA_TRY_INVOKE(1, &video::Player::setAutoRemove);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_setPlayMode(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:setPlayMode");
	LUA_TRY_INVOKE(1, &video::Player::setPlayMode);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_setStep(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:setStep");
	LUA_TRY_INVOKE(1, &video::Player::setStep);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_setVideoEndCallback(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:setVideoEndCallback");
	LUA_TRY_INVOKE(1, &video::Player::setVideoEndCallback);
	LUA_INVOKE_FOOTER("1");
}
int lua_video_Player_startPlayback(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:startPlayback");
	LUA_TRY_INVOKE(0, &video::Player::startPlayback);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_stopPlayback(lua_State* lua_S)
{
	LUA_INVOKE_HEADER("video.Player", "video.Player:stopPlayback");
	LUA_TRY_INVOKE(0, &video::Player::stopPlayback);
	LUA_INVOKE_FOOTER("0");
}
int lua_video_Player_create(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("video.Player", "video.Player:create");
	LUA_TRY_INVOKE_R(1, &video::Player::create);
	LUA_SINVOKE_FOOTER("1");
}
int lua_video_Player_createAsync_1(lua_State* lua_S)
{
	LUA_SINVOKE_HEADER("video.Player", "video.Player:createAsync");
	if (argc == 2 && !ok && !lua::video_detail::stringArgument(lua_S, 2)) { arg_cur = 1; } else {
	LUA_TRY_INVOKE_R(2, (static_cast<cc::IntrusivePtr<video::Player>(*)(std::string, const video::PlaybackOptions&)>(&video::Player::createAsync)));
	}
	if (argc == 1 && !ok && !lua::video_detail::stringArgument(lua_S, 2)) { arg_cur = 1; } else {
	LUA_TRY_INVOKE_R(1, [](std::string arg0){{return video::Player::createAsync(std::move(arg0));}});
	}
	LUA_SINVOKE_FOOTER("1,2");
}
int luaReg_cc_video_texture_videoPlayer(lua_State* lua_S)
{
	LUA_ENTRY("video");
	LUA_CLS_DEF_BASE(video::Player, "Player", "video.Player",
		cc::Sprite, "cc.Sprite",
		nullptr, nullptr);
	LUA_METHOD("advance", lua_video_Player_advance);
	LUA_METHOD("advanceFrame", lua_video_Player_advanceFrame);
	LUA_METHOD("closeAsync", lua_video_Player_closeAsync);
	LUA_METHOD("getAsyncSnapshot", lua_video_Player_getAsyncSnapshot);
	LUA_METHOD("getAudioVolume", lua_video_Player_getAudioVolume);
	LUA_METHOD("getDecoder", lua_video_Player_getDecoder);
	LUA_METHOD("isAudioMuted", lua_video_Player_isAudioMuted);
	LUA_METHOD("pausePlayback", lua_video_Player_pausePlayback);
	LUA_METHOD("resumePlayback", lua_video_Player_resumePlayback);
	LUA_METHOD("saveCurrentFrame", lua_video_Player_saveCurrentFrame);
	LUA_METHOD("seekFrame", lua_video_Player_seekFrame);
	LUA_METHOD("seekTime", lua_video_Player_seekTime);
	LUA_METHOD("setAudioMuted", lua_video_Player_setAudioMuted);
	LUA_METHOD("setAudioVolume", lua_video_Player_setAudioVolume);
	LUA_METHOD("setAutoRemove", lua_video_Player_setAutoRemove);
	LUA_METHOD("setPlayMode", lua_video_Player_setPlayMode);
	LUA_METHOD("setStep", lua_video_Player_setStep);
	LUA_METHOD("setVideoEndCallback", lua_video_Player_setVideoEndCallback);
	LUA_METHOD("startPlayback", lua_video_Player_startPlayback);
	LUA_METHOD("stopPlayback", lua_video_Player_stopPlayback);
	LUA_METHOD("create", lua_video_Player_create);
	LUA_METHOD("createAsync", lua_video_Player_createAsync_1);
	LUA_CLS_END();
	LUA_ENTRY_END(1);
	return 0;
}

int register_all_cc_video_texture(lua_State* lua_S)
{
	luaReg_cc_video_texture_videoPlayMode(lua_S);
	luaReg_cc_video_texture_videoDecodePolicy(lua_S);
	luaReg_cc_video_texture_videoDecoder(lua_S);
	luaReg_cc_video_texture_videoPlayer(lua_S);
	return 0;
}
