# The Windows cocos PCH includes yasio, which redefines EAGAIN as WSATRY_AGAIN.
# FFmpeg uses the C runtime errno value in these translation units.
if(WIN32)
    target_sources(${COCOS_CORE_LIB} PRIVATE
        video/windows/D3DAlpha.cpp
        video/windows/D3DAlpha.h
        video/windows/D3DFrame.cpp
        video/windows/D3DFrame.h
        video/windows/D3DVulkan.cpp
        video/windows/D3DVulkan.h
    )
    target_link_libraries(${COCOS_CORE_LIB} PRIVATE d3d11 dxgi dxguid)
    set_source_files_properties(video/ffmpeg/FFDemuxer.cpp video/ffmpeg/FFInputStream.cpp video/ffmpeg/Vp9Alpha.cpp
        video/VideoAVDecoder.cpp video/windows/D3DAlpha.cpp video/windows/D3DFrame.cpp video/windows/D3DVulkan.cpp
        PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

if(APPLE)
    target_sources(${COCOS_CORE_LIB} PRIVATE
        video/apple/VTFrame.mm
        video/apple/VTFrame.h
        video/apple/VTShader.h
    )
    set_source_files_properties(video/apple/VTFrame.mm PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(${COCOS_CORE_LIB} PRIVATE "-framework CoreVideo" "-framework VideoToolbox")
endif()

if(LINUX)
    target_sources(${COCOS_CORE_LIB} PRIVATE
        video/linux/DmaFrame.h
        video/linux/DmaVulkan.h
        video/linux/DmaVulkan.cpp
    )
    set_source_files_properties(video/linux/DmaVulkan.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    option(CC_VIDEO_DAV1D "Linux software AV1 fallback for FFmpeg lite" OFF)
    if(CC_VIDEO_DAV1D)
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(CC_DAV1D REQUIRED IMPORTED_TARGET dav1d>=1.0)
        target_compile_definitions(${COCOS_CORE_LIB} PRIVATE CC_VIDEO_DAV1D=1)
        target_link_libraries(${COCOS_CORE_LIB} PRIVATE PkgConfig::CC_DAV1D)
        target_sources(${COCOS_CORE_LIB} PRIVATE video/ffmpeg/Dav1dDecoder.h)
    endif()
endif()

if(ANDROID)
    target_sources(${COCOS_CORE_LIB} PRIVATE
        video/android/AhbFrame.cpp
        video/android/AhbFrame.h
        video/android/AhbShader.h
        video/android/AhbVulkan.cpp
        video/android/AhbVulkan.h
        video/android/Vp9Surfaces.cpp
        video/android/Vp9Surfaces.h
        video/android/AndroidAv1.cpp
        video/android/AndroidAv1.h
        video/android/VideoUpload.cpp
        video/android/VideoUpload.h
    )
    set_source_files_properties(
        video/android/AhbFrame.cpp
        video/android/AhbVulkan.cpp
        video/android/Vp9Surfaces.cpp
        video/android/AndroidAv1.cpp
        video/android/VideoUpload.cpp
        PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(${COCOS_CORE_LIB} PRIVATE mediandk android dl)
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
    video/ffmpeg/Vp9Alpha.cpp
    video/ffmpeg/Vp9Alpha.h
    video/VideoColor.cpp
    video/VideoColor.h
    video/VideoCommon.cpp
    video/VideoCommon.h
    video/NativeOutput.h
    video/NativeFrame.h
    video/UploadBuffer.h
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
