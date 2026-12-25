# The Windows cocos PCH includes yasio, which redefines EAGAIN as WSATRY_AGAIN.
# FFmpeg uses the C runtime errno value in these translation units.
if(WIN32)
    set_source_files_properties(video/ffmpeg/FFDemuxer.cpp video/ffmpeg/FFInputStream.cpp
        video/VideoAVDecoder.cpp
        PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

if(APPLE)
    target_sources(${COCOS_CORE_LIB} PRIVATE video/VTFrame.mm video/VTShader.h)
    set_source_files_properties(video/VTFrame.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(${COCOS_CORE_LIB} PRIVATE "-framework CoreVideo" "-framework VideoToolbox")
endif()

if(ANDROID)
    target_sources(${COCOS_CORE_LIB} PRIVATE video/AhbFrame.cpp video/AhbFrame.h video/AhbVulkan.cpp video/AhbVulkan.h)
    target_sources(${COCOS_CORE_LIB} PRIVATE video/AndroidAv1.cpp video/AndroidAv1.h)
    target_sources(${COCOS_CORE_LIB} PRIVATE video/VideoUpload.cpp video/VideoUpload.h)
    target_link_libraries(${COCOS_CORE_LIB} PRIVATE mediandk android dl)
    set_source_files_properties(video/AndroidAv1.cpp video/AhbFrame.cpp video/AhbVulkan.cpp video/VideoUpload.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

target_sources(${COCOS_CORE_LIB} PRIVATE
    video/ffmpeg/FFAvio.cpp
    video/ffmpeg/FFAvio.h
    video/ffmpeg/FFCodec.cpp
    video/ffmpeg/FFCodec.h
    video/ffmpeg/FFDecoderIO.h
    video/ffmpeg/FFDemuxer.cpp
    video/ffmpeg/FFDemuxer.h
    video/ffmpeg/FFFrameQueue.cpp
    video/ffmpeg/FFFrameQueue.h
    video/ffmpeg/FFFrameReceiver.h
    video/ffmpeg/FFHardware.cpp
    video/ffmpeg/FFHardware.h
    video/FFInfo.h
    video/ffmpeg/FFInputStream.cpp
    video/ffmpeg/FFInputStream.h
    video/ffmpeg/FFPointer.h
    video/VideoColor.cpp
    video/VideoColor.h
    video/VideoCommon.cpp
    video/VideoCommon.h
    video/NativeOutput.h
    video/NativeFrame.h
    video/VideoAsync.h
    video/VideoAudioSink.cpp
    video/VideoAudioSink.h
    video/VideoAVDecoder.cpp
    video/VideoAVDecoder.h
    video/VideoDecoder.cpp
    video/VideoDecoder.h
    video/VideoDecodeWorker.cpp
    video/VideoDecodeWorker.h
    video/VideoPlayMode.h
    video/VideoPlayback.cpp
    video/VideoPlayback.h
    video/VideoPlayer.cpp
    video/VideoPlayer.h
)
