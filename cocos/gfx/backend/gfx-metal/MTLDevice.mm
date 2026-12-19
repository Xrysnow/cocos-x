/****************************************************************************
 Copyright (c) 2019-2022 Xiamen Yaji Software Co., Ltd.

 http://www.cocos.com

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated engine source code (the "Software"), a limited,
 worldwide, royalty-free, non-assignable, revocable and non-exclusive license
 to use Cocos Creator solely to develop games on your target platforms. You shall
 not use Cocos Creator software for developing other software or tools that's
 used for developing games. You are not granted to publish, distribute,
 sublicense, and/or sell copies of Cocos Creator.

 The software or tools in this License Agreement are licensed, not sold.
 Xiamen Yaji Software Co., Ltd. reserves all rights not expressly granted to you.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
****************************************************************************/

#import "MTLDevice.h"
#import "MTLBuffer.h"
#import "MTLCommandBuffer.h"
#import "MTLConfig.h"
#import "MTLDescriptorSet.h"
#import "MTLDescriptorSetLayout.h"
#import "MTLFramebuffer.h"
#import "MTLGPUObjects.h"
#import "MTLInputAssembler.h"
#import "MTLPipelineLayout.h"
#import "MTLPipelineState.h"
#import "MTLQueryPool.h"
#import "MTLQueue.h"
#import "MTLRenderPass.h"
#import "MTLSampler.h"
#import "MTLSemaphore.h"
#import "MTLShader.h"
#import "MTLSwapchain.h"
#import "MTLTexture.h"
#import "base/Log.h"
#import "profiler/Profiler.h"
#import <thread>
#include <atomic>
#include <climits>
#include <cstdlib>
#include <memory>

#if CC_PLATFORM == CC_PLATFORM_MACOS && __has_feature(objc_arc)
#error "GFX Metal on macOS requires -fno-objc-arc"
#endif

namespace cc {
namespace gfx {

CCMTLDevice *CCMTLDevice::_instance = nullptr;

CCMTLDevice *CCMTLDevice::getInstance() {
    return CCMTLDevice::_instance;
}

CCMTLDevice::CCMTLDevice() {
    _api = API::METAL;
    _deviceName = "Metal";

    _caps.supportQuery = true;
    _caps.clipSpaceMinZ = 0.0f;
    _caps.screenSpaceSignY = -1.0f;
    _caps.clipSpaceSignY = 1.0f;

    _presentCompletionGroup = dispatch_group_create();
    _captureQueue = dispatch_queue_create("cc.metal.target-capture", DISPATCH_QUEUE_SERIAL);
    for (auto &group : _frameCompletionGroups) group = dispatch_group_create();
    CCMTLDevice::_instance = this;
}

CCMTLDevice::~CCMTLDevice() {
    for (auto &group : _frameCompletionGroups) {
        dispatch_release(group);
        group = nullptr;
    }
    dispatch_release(_presentCompletionGroup);
    _presentCompletionGroup = nullptr;
    if (_captureQueue) dispatch_release(_captureQueue);
    CCMTLDevice::_instance = nullptr;
}

bool CCMTLDevice::doInit(const DeviceInfo &info) {
    id<MTLDevice> mtlDevice = MTLCreateSystemDefaultDevice();
    if (!mtlDevice) {
        CC_LOG_ERROR("GFX Metal: MTLCreateSystemDefaultDevice returned nil");
        return false;
    }

    _gpuDeviceObj = ccnew CCMTLGPUDeviceObject;

    _currentFrameIndex = 0;

    _mtlDevice = mtlDevice;

    NSString *deviceName = [mtlDevice name];
    _renderer = [deviceName UTF8String];
    NSArray* nameArr = [deviceName componentsSeparatedByString:@" "];
    if ([nameArr count] > 0) {
        _vendor = [nameArr[0] UTF8String];
    }
    _mtlFeatureSet = mu::highestSupportedFeatureSet(mtlDevice);
    _version = std::to_string(_mtlFeatureSet);

    const auto gpuFamily = mu::getGPUFamily(MTLFeatureSet(_mtlFeatureSet));
    _indirectDrawSupported = mu::isIndirectDrawSupported(gpuFamily);
    _caps.maxVertexAttributes = mu::getMaxVertexAttributes(gpuFamily);
    _caps.maxTextureUnits = _caps.maxVertexTextureUnits = mu::getMaxEntriesInTextureArgumentTable(gpuFamily);
    _maxSamplerUnits = mu::getMaxEntriesInSamplerStateArgumentTable(gpuFamily);
    _caps.maxTextureSize = mu::getMaxTexture2DWidthHeight(gpuFamily);
    _caps.maxCubeMapTextureSize = mu::getMaxCubeMapTextureWidthHeight(gpuFamily);
    _caps.maxColorRenderTargets = mu::getMaxColorRenderTarget(gpuFamily);
    _caps.uboOffsetAlignment = mu::getMinBufferOffsetAlignment(gpuFamily);
    _caps.maxComputeWorkGroupInvocations = mu::getMaxThreadsPerGroup(gpuFamily);
    _caps.maxFragmentUniformVectors = 256;
    _caps.maxVertexUniformVectors = 256;
    _caps.maxUniformBufferBindings = mu::getMaxUniformBufferBindings(gpuFamily);
    _maxBufferBindingIndex = mu::getMaxEntriesInBufferArgumentTable(gpuFamily);
    _icbSuppored = mu::isIndirectCommandBufferSupported(MTLFeatureSet(_mtlFeatureSet));
    _isSamplerDescriptorCompareFunctionSupported = mu::isSamplerDescriptorCompareFunctionSupported(gpuFamily);

    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        _gpuStagingBufferPools[i] = ccnew CCMTLGPUStagingBufferPool(mtlDevice);
    }

    initFormatFeatures(gpuFamily);

    ccstd::string compressedFormats;

    if (getFormatFeatures(Format::BC1_SRGB_ALPHA) != FormatFeature::NONE) {
        compressedFormats += "dxt ";
    }

    if (getFormatFeatures(Format::ETC2_RGBA8) != FormatFeature::NONE) {
        compressedFormats += "etc2 ";
    }

    if (getFormatFeatures(Format::ASTC_RGBA_4X4) != FormatFeature::NONE) {
        compressedFormats += "astc ";
    }

    if (getFormatFeatures(Format::PVRTC_RGBA2) != FormatFeature::NONE) {
        compressedFormats += "pvrtc ";
    }

    _features[toNumber(Feature::INSTANCED_ARRAYS)] = true;
    _features[toNumber(Feature::MULTIPLE_RENDER_TARGETS)] = true;
    _features[toNumber(Feature::BLEND_MINMAX)] = true;
    _features[toNumber(Feature::ELEMENT_INDEX_UINT)] = true;
    _features[toNumber(Feature::COMPUTE_SHADER)] = true;
    _features[toNumber(Feature::INPUT_ATTACHMENT_BENEFIT)] = true;
    _features[toNumber(Feature::SUBPASS_COLOR_INPUT)] = true;
    _features[toNumber(Feature::SUBPASS_DEPTH_STENCIL_INPUT)] = false;
    _features[toNumber(Feature::RASTERIZATION_ORDER_NOCOHERENT)] = true;

    if (@available(iOS 13.0, macOS 10.15, *)) {
        // detph resolve requires MTLGPUFamilyApple3 while stencil resolve requires MTLGPUFamilyApple5
        _features[toNumber(Feature::MULTI_SAMPLE_RESOLVE_DEPTH_STENCIL)] = [mtlDevice supportsFamily:MTLGPUFamilyApple5];
        _features[toNumber(Feature::MULTI_SAMPLE_RESOLVE_DEPTH_STENCIL)] |= [mtlDevice supportsFamily:MTLGPUFamilyMac2];
    } else {
#if CC_PLATFORM == CC_PLATFORM_IOS
        id<MTLDevice> device = static_cast<id<MTLDevice>>(_mtlDevice);
        _features[toNumber(Feature::MULTI_SAMPLE_RESOLVE_DEPTH_STENCIL)] = [device supportsFeatureSet:MTLFeatureSet_iOS_GPUFamily2_v4];
#elif CC_PLATFORM == CC_PLATFORM_MACOS
        _features[toNumber(Feature::MULTI_SAMPLE_RESOLVE_DEPTH_STENCIL)] = false;
#endif
    }

    QueueInfo queueInfo;
    queueInfo.type = QueueType::GRAPHICS;
    _queue = createQueue(queueInfo);

    QueryPoolInfo queryPoolInfo{QueryType::OCCLUSION, DEFAULT_MAX_QUERY_OBJECTS, true};
    _queryPool = createQueryPool(queryPoolInfo);

    CommandBufferInfo cmdBuffInfo;
    cmdBuffInfo.type = CommandBufferType::PRIMARY;
    cmdBuffInfo.queue = _queue;
    _cmdBuff = createCommandBuffer(cmdBuffInfo);

    CCMTLGPUGarbageCollectionPool::getInstance()->initialize(std::bind(&CCMTLDevice::currentFrameIndex, this));

    CC_LOG_INFO("Metal Feature Set: %s", mu::featureSetToString(MTLFeatureSet(_mtlFeatureSet)).c_str());

    return true;
}

void CCMTLDevice::doDestroy() {
    waitForIdle();
    drainTargetCaptures();
    CC_SAFE_DELETE(_gpuDeviceObj);

    CC_SAFE_DESTROY_AND_DELETE(_queryPool)
    CC_SAFE_DESTROY_AND_DELETE(_cmdBuff);
    CC_SAFE_DESTROY_AND_DELETE(_queue);

    CCMTLGPUGarbageCollectionPool::getInstance()->flush();

    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        CC_SAFE_DELETE(_gpuStagingBufferPools[i]);
        _gpuStagingBufferPools[i] = nullptr;
    }

    cc::gfx::mu::clearUtilResource();

    CCMTLTexture::deleteDefaultTexture();
    CCMTLSampler::deleteDefaultSampler();
    // The helpers above may enqueue deferred releases after the first flush.
    CCMTLGPUGarbageCollectionPool::getInstance()->flush();
    [(id<MTLDevice>)_mtlDevice release];
    _mtlDevice = nullptr;
    _mtlCommandQueue = nullptr;

    CC_ASSERT(!_memoryStatus.bufferSize);  // Buffer memory leaked
    CC_ASSERT(!_memoryStatus.textureSize); // Texture memory leaked
}

void CCMTLDevice::frameSync() {
    CC_ASSERT(_cmdBuff);
    auto* cmdBuff = static_cast<CCMTLCommandBuffer*>(_cmdBuff);
    cmdBuff->waitFence();
}

void CCMTLDevice::acquire(Swapchain *const *swapchains, uint32_t count) {
    // A frame slot is reusable only after its previous GPU completion callback
    // has finished resetting staging storage and clearing deferred releases.
    dispatch_group_wait(_frameCompletionGroups[_currentFrameIndex], DISPATCH_TIME_FOREVER);
    if (_onAcquire) _onAcquire->execute();

    for (uint32_t i = 0; i < count; ++i) {
        static_cast<CCMTLSwapchain *>(swapchains[i])->acquire();
    }

    // Clear queue stats
    CCMTLQueue *queue = static_cast<CCMTLQueue *>(_queue);
    queue->gpuQueueObj()->numDrawCalls = 0;
    queue->gpuQueueObj()->numInstances = 0;
    queue->gpuQueueObj()->numTriangles = 0;
}

void CCMTLDevice::notifySubmitted(CCMTLCommandBuffer *commandBuffer) {
    _pendingSubmissions.push_back(commandBuffer);
}

void CCMTLDevice::markGpuCompletion(const GpuCompletion &completion) {
    _gpuCompletions.push_back(completion);
}

void CCMTLDevice::pollGpuCompletions(bool wait) {
    if (wait) waitForIdle();
}

void CCMTLDevice::waitForIdle() {
    if (!_queue) return;
    @autoreleasepool {
        // Finish a partially encoded/enqueued command buffer before placing a
        // marker behind it, otherwise that marker could wait forever.
        if (_cmdBuff) static_cast<CCMTLCommandBuffer *>(_cmdBuff)->drainUnsubmitted();
        // Submitted work still owes its fence even if its drawable was lost.
        if (!_pendingSubmissions.empty() || !_gpuCompletions.empty()) present();
        auto *queue = static_cast<CCMTLQueue *>(_queue);
        if (!queue->gpuQueueObj()) return;
        id<MTLCommandBuffer> marker = [queue->gpuQueueObj()->mtlCommandQueue commandBuffer];
        [marker commit];
        [marker waitUntilCompleted];
        // GPU completion alone does not establish that our CPU callbacks have
        // finished touching staging pools and command-buffer semaphores.
        dispatch_group_wait(_presentCompletionGroup, DISPATCH_TIME_FOREVER);
    }
}

void CCMTLDevice::present() {
    CC_PROFILE(CCMTLDevicePresent);
    if (_pendingSubmissions.empty() && _gpuCompletions.empty()) {
        // A canceled acquisition has never consumed an in-flight quota.
        for (auto *swapchain : _swapchains) swapchain->release();
        return;
    }
    @autoreleasepool {
        CCMTLQueue *queue = static_cast<CCMTLQueue *>(_queue);
        _numDrawCalls = queue->gpuQueueObj()->numDrawCalls;
        _numInstances = queue->gpuQueueObj()->numInstances;
        _numTriangles = queue->gpuQueueObj()->numTriangles;

        const auto tempIndex = _currentFrameIndex;
        _currentBufferPoolId = _currentFrameIndex;
        const auto nextIndex = (_currentFrameIndex + 1) % MAX_FRAMES_IN_FLIGHT;
        ccstd::vector<CCMTLCommandBuffer *> submitted;
        submitted.swap(_pendingSubmissions);
        ccstd::vector<GpuCompletion> completions;
        completions.swap(_gpuCompletions);
        const auto presentCount = ++_presentCount;
        bool trace = false;

        bool dropDrawable = false;
#if CC_DEBUG > 0
        const char *drop = std::getenv("CC_P2_DROP_PRESENT_DRAWABLE");
        dropDrawable = drop && drop[0] == '1';
        const char *traceValue = std::getenv("CC_P2_TRACE_METAL");
        trace = traceValue && traceValue[0] == '1';
#endif
        id<MTLCommandBuffer> cmdBuffer = [queue->gpuQueueObj()->mtlCommandQueue commandBuffer];
        [cmdBuffer enqueue];
        for (auto *swapchain : _swapchains) {
            auto drawable = swapchain->currentDrawable();
            if (drawable && !dropDrawable) [cmdBuffer presentDrawable:drawable];
            // presentDrawable keeps its own reference until GPU completion.
            swapchain->release();
        }
        // Always submit this completion marker, including a nil-drawable frame.
        dispatch_group_enter(_presentCompletionGroup);
        dispatch_group_enter(_frameCompletionGroups[tempIndex]);
        [cmdBuffer addCompletedHandler:^(id<MTLCommandBuffer> commandBuffer) {
            onPresentCompleted(tempIndex);
            for (auto *buffer : submitted) buffer->signalFence();
            for (const auto &completion : completions) completion->store(true, std::memory_order_release);
            if (trace && (presentCount == 1 || presentCount == 120)) {
                CC_LOG_INFO("P2 Metal present completed: frame=%llu submitted=%zu dropDrawable=%d status=%lu",
                            static_cast<unsigned long long>(presentCount), submitted.size(), dropDrawable,
                            static_cast<unsigned long>(commandBuffer.status));
            }
            dispatch_group_leave(_frameCompletionGroups[tempIndex]);
            dispatch_group_leave(_presentCompletionGroup);
        }];
        [cmdBuffer commit];
        // Publish the next slot only when it is safe. Uploads and resource
        // destruction can occur between frames, including while zero B/hidden
        // windows skip acquire entirely; waiting only in acquire is too late.
        dispatch_group_wait(_frameCompletionGroups[nextIndex], DISPATCH_TIME_FOREVER);
        _currentFrameIndex = nextIndex;
    }
}

void CCMTLDevice::onPresentCompleted(uint32_t index) {
    if (index >= 0 && index < MAX_FRAMES_IN_FLIGHT) {
        CCMTLGPUStagingBufferPool *bufferPool = _gpuStagingBufferPools[index];
        if (bufferPool) {
            bufferPool->reset();
            bufferPool->shrinkSize();
            CCMTLGPUGarbageCollectionPool::getInstance()->clear(index);
        }
    }
}

Queue *CCMTLDevice::createQueue() {
    return ccnew CCMTLQueue;
}

QueryPool *CCMTLDevice::createQueryPool() {
    return ccnew CCMTLQueryPool;
}

CommandBuffer *CCMTLDevice::createCommandBuffer(const CommandBufferInfo &info, bool /*hasAgent*/) {
    return ccnew CCMTLCommandBuffer;
}

Buffer *CCMTLDevice::createBuffer() {
    return ccnew CCMTLBuffer;
}

Texture *CCMTLDevice::createTexture() {
    return ccnew CCMTLTexture;
}

Shader *CCMTLDevice::createShader() {
    return ccnew CCMTLShader;
}

InputAssembler *CCMTLDevice::createInputAssembler() {
    return ccnew CCMTLInputAssembler;
}

RenderPass *CCMTLDevice::createRenderPass() {
    return ccnew CCMTLRenderPass;
}

Framebuffer *CCMTLDevice::createFramebuffer() {
    return ccnew CCMTLFramebuffer;
}

DescriptorSet *CCMTLDevice::createDescriptorSet() {
    return ccnew CCMTLDescriptorSet;
}

DescriptorSetLayout *CCMTLDevice::createDescriptorSetLayout() {
    return ccnew CCMTLDescriptorSetLayout;
}

PipelineLayout *CCMTLDevice::createPipelineLayout() {
    return ccnew CCMTLPipelineLayout;
}

PipelineState *CCMTLDevice::createPipelineState() {
    return ccnew CCMTLPipelineState;
}

Sampler *CCMTLDevice::createSampler(const SamplerInfo &info) {
    return ccnew CCMTLSampler(info);
}

Swapchain *CCMTLDevice::createSwapchain() {
    return ccnew CCMTLSwapchain;
}

void CCMTLDevice::copyBuffersToTexture(const uint8_t *const *buffers, Texture *texture, const BufferTextureCopy *regions, uint32_t count) {
    CC_PROFILE(CCMTLDeviceCopyBuffersToTexture);
    // This assumes the default command buffer will get submitted every frame,
    // which is true for now but may change in the future. This approach gives us
    // the wiggle room to leverage immediate update vs. copy-upload strategies without
    // breaking compatibilities. When we reached some conclusion on this subject,
    // getting rid of this interface all together may become a better option.
    static_cast<CCMTLCommandBuffer *>(_cmdBuff)->copyBuffersToTexture(buffers, texture, regions, count);
}

bool CCMTLDevice::copyTextureToBuffers(Texture *src, uint8_t *const *buffers, const BufferTextureCopy *region, uint32_t count) {
    CC_PROFILE(CCMTLDeviceCopyTextureToBuffers);
    return static_cast<CCMTLCommandBuffer *>(_cmdBuff)->copyTextureToBuffers(src, buffers, region, count);
}

namespace {
struct TargetReadback {
    id<MTLBuffer> buffer = nil;
    dispatch_semaphore_t ready = dispatch_semaphore_create(0);
    std::atomic_bool completed{false};
    CCMTLDevice::TargetCapture consume;

    ~TargetReadback() {
        [buffer release];
        if (ready) dispatch_release(ready);
    }
};
} // namespace

void CCMTLDevice::recordTargetCapture(void *native, const Texture *source, TargetCapture consume) {
    if (!native || !source || !consume || !_captureQueue) return;
    const auto *raw = static_cast<const CCMTLTexture *>(source->getRaw());
    if (!raw || raw->getFormat() != Format::RGBA8) return;
    id<MTLTexture> texture = raw->getMTLTexture();
    if (!texture || texture.framebufferOnly || texture.textureType != MTLTextureType2D ||
        texture.pixelFormat != MTLPixelFormatRGBA8Unorm || texture.sampleCount != 1 ||
        texture.mipmapLevelCount != 1 || texture.arrayLength != 1) return;
    if (@available(macOS 11.0, iOS 10.0, *)) {
        if (texture.storageMode == MTLStorageModeMemoryless) return;
    }
    // Image::initWithRawData multiplies the RGBA byte count as a signed int.
    const NSUInteger width = texture.width;
    const NSUInteger height = texture.height;
    if (!width || !height || width > INT_MAX / 4 / height) return;
    const NSUInteger rowBytes = width * 4;
    const NSUInteger size = rowBytes * height;

    // The frame staging pool may be reused before the encoder has read the pixels.
    auto job = std::make_shared<TargetReadback>();
    job->consume = std::move(consume);
    job->buffer = [texture.device newBufferWithLength:size options:MTLResourceStorageModeShared];
    if (!job->ready || !job->buffer || !job->buffer.contents) return;

    id<MTLCommandBuffer> commands = static_cast<id<MTLCommandBuffer>>(native);
    id<MTLBlitCommandEncoder> blit = [commands blitCommandEncoder];
    if (!blit) return;
    [blit copyFromTexture:texture sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(0, 0, 0)
              sourceSize:MTLSizeMake(width, height, 1) toBuffer:job->buffer destinationOffset:0
   destinationBytesPerRow:rowBytes destinationBytesPerImage:size];
    [blit endEncoding];

    // A synchronous read or teardown can commit these commands before queue submission.
    [commands addCompletedHandler:^(id<MTLCommandBuffer> submitted) {
        job->completed.store(submitted.status == MTLCommandBufferStatusCompleted);
        dispatch_semaphore_signal(job->ready);
    }];
    // Schedule in recording order so repeated writes to one path stay ordered.
    dispatch_async(_captureQueue, ^{
        @autoreleasepool {
            dispatch_semaphore_wait(job->ready, DISPATCH_TIME_FOREVER);
            auto deliver = std::move(job->consume);
            if (!job->completed.load()) return;
            try {
                deliver(static_cast<const uint8_t *>(job->buffer.contents), uint32_t(width), uint32_t(height));
            } catch (...) {
                CC_LOG_ERROR("Metal target capture: image encoding failed");
            }
        }
    });
}

void CCMTLDevice::drainTargetCaptures() {
    if (_captureQueue) dispatch_sync(_captureQueue, ^{});
}

void CCMTLDevice::getQueryPoolResults(QueryPool *queryPool) {
    CC_PROFILE(CCMTLDeviceGetQueryPoolResults);
    auto *mtlQueryPool = static_cast<CCMTLQueryPool *>(queryPool);
    CCMTLGPUQueryPool *gpuQueryPool = mtlQueryPool->gpuQueryPool();
    auto queryCount = static_cast<uint32_t>(mtlQueryPool->_ids.size());
    CC_ASSERT(queryCount <= mtlQueryPool->getMaxQueryObjects()); // Too many query commands.

    gpuQueryPool->semaphore->wait();
    uint64_t *results = queryCount > 0U ? static_cast<uint64_t *>(gpuQueryPool->visibilityResultBuffer.contents) : nullptr;

    ccstd::unordered_map<uint32_t, uint64_t> mapResults;
    for (auto queryId = 0U; queryId < queryCount; queryId++) {
        uint32_t id = mtlQueryPool->_ids[queryId];
        auto iter = mapResults.find(id);
        if (iter != mapResults.end()) {
            iter->second += results[queryId];
        } else {
            mapResults[id] = results[queryId];
        }
    }

    {
        std::lock_guard<std::mutex> lock(mtlQueryPool->_mutex);
        mtlQueryPool->_results = std::move(mapResults);
    }
}

void CCMTLDevice::onMemoryWarning() {
    for (int i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        _gpuStagingBufferPools[i]->shrinkSize();
    }
}
void CCMTLDevice::initFormatFeatures(uint32_t gpuFamily) {
    const FormatFeature completeFeature = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE | FormatFeature::LINEAR_FILTER | FormatFeature::STORAGE_TEXTURE;

    FormatFeature tempFeature = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE | FormatFeature::STORAGE_TEXTURE;

    _formatFeatures[toNumber(Format::R8UI)] = tempFeature;
    _formatFeatures[toNumber(Format::RG8UI)] = tempFeature;
    _formatFeatures[toNumber(Format::RGBA8UI)] = tempFeature;

    _formatFeatures[toNumber(Format::R16UI)] = tempFeature;
    _formatFeatures[toNumber(Format::RG16UI)] = tempFeature;
    _formatFeatures[toNumber(Format::RGBA16UI)] = tempFeature;

    _formatFeatures[toNumber(Format::R32F)] = tempFeature;
    _formatFeatures[toNumber(Format::RG32F)] = tempFeature;
    _formatFeatures[toNumber(Format::RGBA32F)] = tempFeature;

    if (mu::isUISamplerSupported(gpuFamily)) {
        tempFeature = FormatFeature::RENDER_TARGET | FormatFeature::STORAGE_TEXTURE;
        _formatFeatures[toNumber(Format::R32UI)] = tempFeature;
        _formatFeatures[toNumber(Format::RG32UI)] = tempFeature;
        _formatFeatures[toNumber(Format::RGBA32UI)] = tempFeature;
    } else {
        tempFeature = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE | FormatFeature::STORAGE_TEXTURE;
        _formatFeatures[toNumber(Format::R32UI)] = tempFeature;
        _formatFeatures[toNumber(Format::RG32UI)] = tempFeature;
        _formatFeatures[toNumber(Format::RGBA32UI)] = tempFeature;
    }

    if (mu::isRGB10A2UIStorageSupported(gpuFamily)) {
        _formatFeatures[toNumber(Format::RGB10A2UI)] = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE;
    } else {
        _formatFeatures[toNumber(Format::RGB10A2UI)] = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE | FormatFeature::STORAGE_TEXTURE;
    }

    tempFeature = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE | FormatFeature::LINEAR_FILTER | FormatFeature::STORAGE_TEXTURE;
    _formatFeatures[toNumber(Format::BGRA8)] = tempFeature;
    _formatFeatures[toNumber(Format::R8SN)] = tempFeature;
    _formatFeatures[toNumber(Format::RG8SN)] = tempFeature;
    _formatFeatures[toNumber(Format::RGBA8SN)] = tempFeature;

    _formatFeatures[toNumber(Format::R8)] = tempFeature;
    _formatFeatures[toNumber(Format::RG8)] = tempFeature;
    _formatFeatures[toNumber(Format::RGBA8)] = tempFeature;

    _formatFeatures[toNumber(Format::R16F)] = tempFeature;
    _formatFeatures[toNumber(Format::RG16F)] = tempFeature;
    _formatFeatures[toNumber(Format::RGBA16F)] = tempFeature;

    _formatFeatures[toNumber(Format::R11G11B10F)] = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE;
    _formatFeatures[toNumber(Format::RGB9E5)] = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE;

    if (mu::isDDepthStencilFilterSupported(gpuFamily)) {
        _formatFeatures[toNumber(Format::DEPTH)] = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE;
        _formatFeatures[toNumber(Format::DEPTH_STENCIL)] = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE;
    } else {
        _formatFeatures[toNumber(Format::DEPTH)] = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE | FormatFeature::LINEAR_FILTER;
        _formatFeatures[toNumber(Format::DEPTH_STENCIL)] = FormatFeature::RENDER_TARGET | FormatFeature::SAMPLED_TEXTURE | FormatFeature::LINEAR_FILTER;
    }

    const FormatFeature compressedFeature = FormatFeature::SAMPLED_TEXTURE | FormatFeature::LINEAR_FILTER;
    if (mu::isPVRTCSuppported(gpuFamily)) {
        _formatFeatures[toNumber(Format::PVRTC_RGB2)] = compressedFeature;
        _formatFeatures[toNumber(Format::PVRTC_RGBA2)] = compressedFeature;
        _formatFeatures[toNumber(Format::PVRTC_RGB4)] = compressedFeature;
        _formatFeatures[toNumber(Format::PVRTC_RGBA4)] = compressedFeature;
    }
    if (mu::isEAC_ETCCSuppported(gpuFamily)) {
        _formatFeatures[toNumber(Format::ETC2_RGB8)] = compressedFeature;
        _formatFeatures[toNumber(Format::ETC2_RGBA8)] = compressedFeature;
        _formatFeatures[toNumber(Format::ETC2_SRGB8)] = compressedFeature;
        _formatFeatures[toNumber(Format::ETC2_SRGB8_A8)] = compressedFeature;
        _formatFeatures[toNumber(Format::ETC2_RGB8_A1)] = compressedFeature;
        _formatFeatures[toNumber(Format::ETC2_SRGB8_A1)] = compressedFeature;
    }
    if (mu::isASTCSuppported(gpuFamily)) {
        _formatFeatures[toNumber(Format::ASTC_RGBA_4X4)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_5X4)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_5X5)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_6X5)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_6X6)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_8X5)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_8X6)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_8X8)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_10X5)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_10X6)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_10X8)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_10X10)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_12X10)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_RGBA_12X12)] = compressedFeature;

        _formatFeatures[toNumber(Format::ASTC_SRGBA_4X4)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_5X4)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_5X5)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_6X5)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_6X6)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_8X5)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_8X6)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_8X8)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_10X5)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_10X6)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_10X8)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_10X10)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_12X10)] = compressedFeature;
        _formatFeatures[toNumber(Format::ASTC_SRGBA_12X12)] = compressedFeature;
    }

    if (mu::isBCSupported(gpuFamily)) {
        _formatFeatures[toNumber(Format::BC1)] = compressedFeature;
        _formatFeatures[toNumber(Format::BC1_ALPHA)] = compressedFeature;
        _formatFeatures[toNumber(Format::BC1_SRGB)] = compressedFeature;
        _formatFeatures[toNumber(Format::BC1_SRGB_ALPHA)] = compressedFeature;
        _formatFeatures[toNumber(Format::BC2)] = compressedFeature;
        _formatFeatures[toNumber(Format::BC2_SRGB)] = compressedFeature;
        _formatFeatures[toNumber(Format::BC3)] = compressedFeature;
        _formatFeatures[toNumber(Format::BC3_SRGB)] = compressedFeature;
    }

    _formatFeatures[toNumber(Format::R8)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG8)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB8)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA8)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R8SN)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG8SN)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB8SN)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA8SN)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R8I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG8I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB8I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA8I)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R8UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG8UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB8UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA8UI)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R16I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG16I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB16I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA16I)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R16UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG16UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB16UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA16UI)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R16F)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG16F)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB16F)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA16F)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R32UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG32UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB32UI)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA32UI)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R32I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG32I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB32I)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA32I)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::R32F)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RG32F)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGB32F)] |= FormatFeature::VERTEX_ATTRIBUTE;
    _formatFeatures[toNumber(Format::RGBA32F)] |= FormatFeature::VERTEX_ATTRIBUTE;

    _formatFeatures[toNumber(Format::RGB10A2)] |= FormatFeature::VERTEX_ATTRIBUTE;
}

SampleCount CCMTLDevice::getMaxSampleCount(Format format, TextureUsage usage, TextureFlags flags) const {
    const SampleCount sampleCounts[] = {
        SampleCount::X64,
        SampleCount::X32,
        SampleCount::X16,
        SampleCount::X8,
        SampleCount::X4,
        SampleCount::X2,
    };
    for (auto sampleCount : sampleCounts) {
        if  ([_mtlDevice supportsTextureSampleCount: static_cast<uint32_t>(sampleCount)]) {
            return sampleCount;
        }
    }
    return SampleCount::X1;
}

} // namespace gfx
} // namespace cc
