/****************************************************************************
 Copyright (c) 2020-2023 Xiamen Yaji Software Co., Ltd.

 http://www.cocos.com

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights to
 use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 of the Software, and to permit persons to whom the Software is furnished to do so,
 subject to the following conditions:

 The above copyright notice and this permission notice shall be included in
 all copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 THE SOFTWARE.
****************************************************************************/

#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
#include "video/android/AhbVulkan.h"
#endif
#include "VKStd.h"

#include "VKCommandBuffer.h"
#include "VKCommands.h"
#include "VKDevice.h"
#include "VKQueue.h"
#include "video/linux/DmaVulkan.h"
#if defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
#include "video/windows/D3DVulkan.h"
#endif

namespace cc {
namespace gfx {

CCVKQueue::CCVKQueue() {
    _typedID = generateObjectID<decltype(this)>();
}

CCVKQueue::~CCVKQueue() {
    destroy();
}

void CCVKQueue::doInit(const QueueInfo & /*info*/) {
    _gpuQueue = std::make_unique<CCVKGPUQueue>();
    _gpuQueue->type = _type;
    cmdFuncCCVKGetDeviceQueue(CCVKDevice::getInstance(), _gpuQueue.get());
}

void CCVKQueue::doDestroy() {
    _gpuQueue = nullptr;
}

void CCVKQueue::submit(CommandBuffer *const *cmdBuffs, uint32_t count) {
    CCVKDevice *device = CCVKDevice::getInstance();
    if (device->gpuDevice()->deviceLost) {
        _gpuQueue->frameSubmitResult = VK_ERROR_DEVICE_LOST;
        device->screenCaptureSubmitted(false);
        return;
    }
    _gpuQueue->commandBuffers.clear();

#if BARRIER_DEDUCTION_LEVEL >= BARRIER_DEDUCTION_LEVEL_BASIC
    device->gpuBarrierManager()->update(device->gpuTransportHub());
#endif
    device->gpuBufferHub()->flush(device->gpuTransportHub());
#if CC_VIDEO_DMABUF
    video::native::prepareSubmit(device, _gpuQueue->queueFamilyIndex);
#endif

#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
    videoSprite::prepareSubmit(device, _gpuQueue->queueFamilyIndex);
#endif
#if defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
    video::d3d::Submission videoSubmission;
    videoSubmission.prepare(device, _gpuQueue->queueFamilyIndex);
#endif
    if (!device->gpuTransportHub()->empty(false)) {
        _gpuQueue->commandBuffers.push_back(device->gpuTransportHub()->packageForFlight(false));
    }

    for (uint32_t i = 0U; i < count; ++i) {
        auto *cmdBuff = static_cast<CCVKCommandBuffer *>(cmdBuffs[i]);
        if (!cmdBuff->_pendingQueue.empty()) {
            _gpuQueue->commandBuffers.push_back(cmdBuff->_pendingQueue.front());
            cmdBuff->_pendingQueue.pop();

            _numDrawCalls += cmdBuff->_numDrawCalls;
            _numInstances += cmdBuff->_numInstances;
            _numTriangles += cmdBuff->_numTriangles;
        }
    }

    if (!device->gpuTransportHub()->empty(true)) {
        _gpuQueue->commandBuffers.push_back(device->gpuTransportHub()->packageForFlight(true));
    }

    size_t waitSemaphoreCount = _gpuQueue->lastSignaledSemaphores.size();
    // pad one extra element (same value) so a validator reading the 32-bit wait-mask array
    // at 64-bit granularity cannot overread a single-element allocation
    // (VUIDs -parameter/00066/04090..04096/00078; see CCVKGPUTransportHub::checkIn)
    _gpuQueue->submitStageMasks.assign(waitSemaphoreCount, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
    _gpuQueue->submitStageMasks.push_back(VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);

    VkSubmitInfo submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submitInfo.waitSemaphoreCount = utils::toUint(waitSemaphoreCount);
    submitInfo.pWaitSemaphores = _gpuQueue->lastSignaledSemaphores.data();
    submitInfo.pWaitDstStageMask = _gpuQueue->submitStageMasks.data();
    submitInfo.commandBufferCount = utils::toUint(_gpuQueue->commandBuffers.size());
    submitInfo.pCommandBuffers = _gpuQueue->commandBuffers.data();
    // signal the per-image render-finished semaphores chosen by acquire(): each one is
    // keyed to the acquired swapchain image and can only be reused after that image's
    // previous present completed (VUID-vkQueueSubmit-pSignalSemaphores-00067).
    // This is independent of the wait list: an out-of-band readback may have consumed
    // the acquire semaphores (clearing lastSignaledSemaphores), but present() still
    // needs the render-finished signals.
    if (!_gpuQueue->currentPresentSemaphores.empty()) {
        submitInfo.signalSemaphoreCount = utils::toUint(_gpuQueue->currentPresentSemaphores.size());
        submitInfo.pSignalSemaphores = _gpuQueue->currentPresentSemaphores.data();
    }

#if defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
    videoSubmission.attach(submitInfo);
#endif
    _gpuQueue->frameSubmitResult = device->gpuFencePool()->submit(_gpuQueue->vkQueue, submitInfo);
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
    videoSprite::submitted(device, _gpuQueue->frameSubmitResult);
#elif defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
    videoSubmission.submitted(_gpuQueue->frameSubmitResult);
#endif
    device->screenCaptureSubmitted(_gpuQueue->frameSubmitResult == VK_SUCCESS);
    if (_gpuQueue->frameSubmitResult != VK_SUCCESS) {
        CC_LOG_ERROR("Vulkan frame submission failed: %d", _gpuQueue->frameSubmitResult);
        return;
    }

    _gpuQueue->lastSignaledSemaphores = _gpuQueue->currentPresentSemaphores;
    _gpuQueue->frameAcquirePending = false; // acquire semaphores have been consumed by this submit
}

} // namespace gfx
} // namespace cc
