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
#include "video/android/VideoUpload.h"
#endif
#include "VKDevice.h"
#include "video/linux/DmaVulkan.h"
#if defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
#include "video/windows/D3DVulkan.h"
#endif
#include <bit>
#include "VKBuffer.h"
#include "VKCommandBuffer.h"
#include "VKCommands.h"
#include "VKDescriptorSet.h"
#include "VKDescriptorSetLayout.h"
#include "VKFramebuffer.h"
#include "VKGPUObjects.h"
#include "VKInputAssembler.h"
#include "VKPipelineCache.h"
#include "VKPipelineLayout.h"
#include "VKPipelineState.h"
#include "VKQueryPool.h"
#include "VKQueue.h"
#include "VKRenderPass.h"
#include "VKScreenCapture.h"
#include "VKShader.h"
#include "VKSwapchain.h"
#include "VKTexture.h"
#include "VKUtils.h"
#include "base/Utils.h"
#include "gfx-base/GFXDef-common.h"
#include "states/VKBufferBarrier.h"
#include "states/VKGeneralBarrier.h"
#include "states/VKSampler.h"
#include "states/VKTextureBarrier.h"

#include "gfx-base/SPIRVUtils.h"
#include "profiler/Profiler.h"

#if CC_SWAPPY_ENABLED
    #include "swappy/swappyVk.h"
#endif

CC_DISABLE_WARNINGS()
#define VMA_IMPLEMENTATION
#include "vk_mem_alloc.h"
#define THSVS_ERROR_CHECK_MIXED_IMAGE_LAYOUT
// remote potential hazard because of programmable blend
// #define THSVS_ERROR_CHECK_POTENTIAL_HAZARD
#define THSVS_SIMPLER_VULKAN_SYNCHRONIZATION_IMPLEMENTATION
#include "thsvs_simpler_vulkan_synchronization.h"
CC_ENABLE_WARNINGS()

namespace cc {
namespace gfx {

static VkResult VKAPI_PTR vkCreateRenderPass2KHRFallback(
    VkDevice device,
    const VkRenderPassCreateInfo2 *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkRenderPass *pRenderPass);

CCVKDevice *CCVKDevice::instance = nullptr;

CCVKDevice *CCVKDevice::getInstance() {
    return CCVKDevice::instance;
}

CCVKDevice::CCVKDevice() {
    _api = API::VULKAN;
    _deviceName = "Vulkan";

    _caps.supportQuery = true;
    _caps.clipSpaceMinZ = 0.0F;
    _caps.screenSpaceSignY = -1.0F;
    _caps.clipSpaceSignY = -1.0F;
    CCVKDevice::instance = this;
}

CCVKDevice::~CCVKDevice() {
    CCVKDevice::instance = nullptr;
}

bool CCVKDevice::doInit(const DeviceInfo & /*info*/) {
    _gpuContext = std::make_unique<CCVKGPUContext>();
    if (!_gpuContext->initialize()) {
        _gpuContext->destroy();
        _gpuContext.reset();
        return false;
    }

    const VkPhysicalDeviceFeatures2 &deviceFeatures2 = _gpuContext->physicalDeviceFeatures2;
    const VkPhysicalDeviceFeatures &deviceFeatures = deviceFeatures2.features;
    // const VkPhysicalDeviceVulkan11Features &deviceVulkan11Features = _gpuContext->physicalDeviceVulkan11Features;
    // const VkPhysicalDeviceVulkan12Features &deviceVulkan12Features = _gpuContext->physicalDeviceVulkan12Features;

    ///////////////////// Device Creation /////////////////////

    _gpuDevice = std::make_unique<CCVKGPUDevice>();
    _gpuDevice->minorVersion = _gpuContext->minorVersion;

    // only enable the absolute essentials
    ccstd::vector<const char *> requestedLayers{};
    ccstd::vector<const char *> requestedExtensions{
        VK_KHR_SWAPCHAIN_EXTENSION_NAME,
        VK_IMG_FORMAT_PVRTC_EXTENSION_NAME,
    };
    requestedExtensions.push_back(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
#if CC_DEBUG
    requestedExtensions.push_back(VK_EXT_DEBUG_MARKER_EXTENSION_NAME);
#endif
#if defined(VK_USE_PLATFORM_WIN32_KHR)
    if (_gpuContext->supportFullScreenExclusive) {
        requestedExtensions.push_back(VK_EXT_FULL_SCREEN_EXCLUSIVE_EXTENSION_NAME);
    }
#endif
    if (_gpuDevice->minorVersion < 2) {
        requestedExtensions.push_back(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME);
    }
    if (_gpuDevice->minorVersion < 1) {
        requestedExtensions.push_back(VK_KHR_DEDICATED_ALLOCATION_EXTENSION_NAME);
        requestedExtensions.push_back(VK_KHR_GET_MEMORY_REQUIREMENTS_2_EXTENSION_NAME);
        requestedExtensions.push_back(VK_KHR_DESCRIPTOR_UPDATE_TEMPLATE_EXTENSION_NAME);
    }

    VkPhysicalDeviceFeatures2 requestedFeatures2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
    VkPhysicalDeviceVulkan11Features requestedVulkan11Features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES};
    VkPhysicalDeviceVulkan12Features requestedVulkan12Features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
    // features should be enabled like this:
    requestedFeatures2.features.textureCompressionASTC_LDR = deviceFeatures.textureCompressionASTC_LDR;
    requestedFeatures2.features.textureCompressionBC = deviceFeatures.textureCompressionBC;
    requestedFeatures2.features.textureCompressionETC2 = deviceFeatures.textureCompressionETC2;
    requestedFeatures2.features.samplerAnisotropy = deviceFeatures.samplerAnisotropy;
    requestedFeatures2.features.depthBounds = deviceFeatures.depthBounds;
    requestedFeatures2.features.multiDrawIndirect = deviceFeatures.multiDrawIndirect;
    requestedFeatures2.features.wideLines = deviceFeatures.wideLines;
    // requestedFeatures2.features.se
    requestedVulkan12Features.separateDepthStencilLayouts = _gpuContext->physicalDeviceVulkan12Features.separateDepthStencilLayouts;

    VkPhysicalDeviceFragmentShadingRateFeaturesKHR shadingRateRequest = {};
    shadingRateRequest.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR;
    shadingRateRequest.attachmentFragmentShadingRate = _gpuContext->physicalDeviceFragmentShadingRateFeatures.attachmentFragmentShadingRate;
    shadingRateRequest.pipelineFragmentShadingRate = _gpuContext->physicalDeviceFragmentShadingRateFeatures.pipelineFragmentShadingRate;

    requestedVulkan12Features.pNext = &shadingRateRequest;

    // NOTE: device layers never worked since Vulkan 1.0 and are ignored by the loader;
    // passing them triggers VUID-VkDeviceCreateInfo-enabledLayerCount-12384 with modern
    // validation layers. Validation is enabled at the instance level instead.
    //if (_gpuContext->validationEnabled) {
    //    requestedLayers.push_back("VK_LAYER_KHRONOS_validation");
    //}

    // check extensions
    uint32_t availableLayerCount;
    VK_CHECK(vkEnumerateDeviceLayerProperties(_gpuContext->physicalDevice, &availableLayerCount, nullptr));
    _gpuDevice->layers.resize(availableLayerCount);
    VK_CHECK(vkEnumerateDeviceLayerProperties(_gpuContext->physicalDevice, &availableLayerCount, _gpuDevice->layers.data()));

    uint32_t availableExtensionCount;
    VK_CHECK(vkEnumerateDeviceExtensionProperties(_gpuContext->physicalDevice, nullptr, &availableExtensionCount, nullptr));
    _gpuDevice->extensions.resize(availableExtensionCount);
    VK_CHECK(vkEnumerateDeviceExtensionProperties(_gpuContext->physicalDevice, nullptr, &availableExtensionCount, _gpuDevice->extensions.data()));

#if CC_SWAPPY_ENABLED
    uint32_t swappyRequiredExtensionCount = 0;
    SwappyVk_determineDeviceExtensions(_gpuContext->physicalDevice, availableExtensionCount,
                                       _gpuDevice->extensions.data(), &swappyRequiredExtensionCount, nullptr);
    ccstd::vector<char *> swappyRequiredExtensions(swappyRequiredExtensionCount);
    ccstd::vector<char> swappyRequiredExtensionsData(swappyRequiredExtensionCount * (VK_MAX_EXTENSION_NAME_SIZE + 1));
    for (uint32_t i = 0; i < swappyRequiredExtensionCount; i++) {
        swappyRequiredExtensions[i] = &swappyRequiredExtensionsData[i * (VK_MAX_EXTENSION_NAME_SIZE + 1)];
    }
    SwappyVk_determineDeviceExtensions(_gpuContext->physicalDevice, availableExtensionCount,
                                       _gpuDevice->extensions.data(), &swappyRequiredExtensionCount, swappyRequiredExtensions.data());
    ccstd::vector<ccstd::string> swappyRequiredExtList(swappyRequiredExtensionCount);

    for (size_t i = 0; i < swappyRequiredExtensionCount; ++i) {
        swappyRequiredExtList[i] = swappyRequiredExtensions[i];
        requestedExtensions.push_back(swappyRequiredExtList[i].c_str());
    }
#endif

#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
    VkPhysicalDeviceSamplerYcbcrConversionFeatures yuv{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SAMPLER_YCBCR_CONVERSION_FEATURES};
    const auto physical = _gpuContext->physicalDevice;
    if (_gpuDevice->minorVersion >= 1 &&
        isExtensionSupported(VK_ANDROID_EXTERNAL_MEMORY_ANDROID_HARDWARE_BUFFER_EXTENSION_NAME, _gpuDevice->extensions) &&
        isExtensionSupported(VK_EXT_QUEUE_FAMILY_FOREIGN_EXTENSION_NAME, _gpuDevice->extensions)) {
        VkPhysicalDeviceFeatures2 query{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        query.pNext = &yuv;
        vkGetPhysicalDeviceFeatures2(physical, &query);
        if (yuv.samplerYcbcrConversion) {
            requestedExtensions.push_back(VK_ANDROID_EXTERNAL_MEMORY_ANDROID_HARDWARE_BUFFER_EXTENSION_NAME);
            requestedExtensions.push_back(VK_EXT_QUEUE_FAMILY_FOREIGN_EXTENSION_NAME);
            if (_gpuDevice->minorVersion >= 2)
                requestedVulkan11Features.samplerYcbcrConversion = VK_TRUE;
            else
                requestedFeatures2.pNext = &yuv;
        }
    }
#endif
#if defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
    const bool videoSharing = _gpuDevice->minorVersion >= 1 &&
        isExtensionSupported(VK_KHR_EXTERNAL_MEMORY_WIN32_EXTENSION_NAME, _gpuDevice->extensions) &&
        isExtensionSupported(VK_KHR_WIN32_KEYED_MUTEX_EXTENSION_NAME, _gpuDevice->extensions);
    if (videoSharing) {
        requestedExtensions.push_back(VK_KHR_EXTERNAL_MEMORY_WIN32_EXTENSION_NAME);
        requestedExtensions.push_back(VK_KHR_WIN32_KEYED_MUTEX_EXTENSION_NAME);
    }
#endif
#if CC_VIDEO_DMABUF
    const char *dmaExtensions[] = {
        VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME,
        VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME,
        VK_EXT_IMAGE_DRM_FORMAT_MODIFIER_EXTENSION_NAME,
        VK_EXT_QUEUE_FAMILY_FOREIGN_EXTENSION_NAME
    };
    const bool dmaSharing = _gpuDevice->minorVersion >= 1 &&
        std::all_of(std::begin(dmaExtensions), std::end(dmaExtensions), [&](const auto *name) {
            return isExtensionSupported(name, _gpuDevice->extensions);
        });
    if (dmaSharing) {
        for (const char *name : dmaExtensions) requestedExtensions.push_back(name);
    }
#endif
    // just filter out the unsupported layers & extensions
    for (const char *layer : requestedLayers) {
        if (isLayerSupported(layer, _gpuDevice->layers)) {
            _layers.push_back(layer);
        }
    }
    for (const char *extension : requestedExtensions) {
        if (isExtensionSupported(extension, _gpuDevice->extensions)) {
            _extensions.push_back(extension);
        }
    }

    // prepare the device queues
    uint32_t queueFamilyPropertiesCount = utils::toUint(_gpuContext->queueFamilyProperties.size());
    ccstd::vector<VkDeviceQueueCreateInfo> queueCreateInfos(queueFamilyPropertiesCount, {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO});
    ccstd::vector<ccstd::vector<float>> queuePriorities(queueFamilyPropertiesCount);

    for (uint32_t queueFamilyIndex = 0U; queueFamilyIndex < queueFamilyPropertiesCount; ++queueFamilyIndex) {
        const VkQueueFamilyProperties &queueFamilyProperty = _gpuContext->queueFamilyProperties[queueFamilyIndex];

        queuePriorities[queueFamilyIndex].resize(queueFamilyProperty.queueCount, 1.0F);

        VkDeviceQueueCreateInfo &queueCreateInfo = queueCreateInfos[queueFamilyIndex];

        queueCreateInfo.queueFamilyIndex = queueFamilyIndex;
        queueCreateInfo.queueCount = queueFamilyProperty.queueCount;
        queueCreateInfo.pQueuePriorities = queuePriorities[queueFamilyIndex].data();
    }

    VkDeviceCreateInfo deviceCreateInfo{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};

    deviceCreateInfo.queueCreateInfoCount = utils::toUint(queueCreateInfos.size());
    deviceCreateInfo.pQueueCreateInfos = queueCreateInfos.data();
    deviceCreateInfo.enabledLayerCount = utils::toUint(_layers.size());
    deviceCreateInfo.ppEnabledLayerNames = _layers.data();
    deviceCreateInfo.enabledExtensionCount = utils::toUint(_extensions.size());
    deviceCreateInfo.ppEnabledExtensionNames = _extensions.data();
    if (_gpuDevice->minorVersion < 1 && !_gpuContext->checkExtension(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME)) {
        deviceCreateInfo.pEnabledFeatures = &requestedFeatures2.features;
    } else {
        deviceCreateInfo.pNext = &requestedFeatures2;
        if (_gpuDevice->minorVersion >= 2) {
            requestedFeatures2.pNext = &requestedVulkan11Features;
            requestedVulkan11Features.pNext = &requestedVulkan12Features;
        }
    }

    const VkResult deviceResult = vkCreateDevice(_gpuContext->physicalDevice, &deviceCreateInfo, nullptr, &_gpuDevice->vkDevice);
    if (deviceResult != VK_SUCCESS) {
        CC_LOG_ERROR("Vulkan device initialization failed: %d", deviceResult);
        _gpuContext->destroy();
        _gpuContext.reset();
        _gpuDevice.reset();
        return false;
    }

    volkLoadDevice(_gpuDevice->vkDevice);
#if CC_VIDEO_DMABUF
    if (dmaSharing && vkGetMemoryFdPropertiesKHR && vkGetPhysicalDeviceImageFormatProperties2 &&
        vkGetPhysicalDeviceFormatProperties2)
        video::native::initialize(_gpuContext->physicalDevice, _gpuDevice->vkDevice);
#endif
#if defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
    if (videoSharing && vkGetMemoryWin32HandlePropertiesKHR)
        video::d3d::initialize(_gpuContext->physicalDevice, _gpuDevice->vkDevice);
#endif

#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
    videoSprite::initialize(yuv.samplerYcbcrConversion && vkGetAndroidHardwareBufferPropertiesANDROID &&
                            vkCreateSamplerYcbcrConversion);
#endif
    SPIRVUtils::getInstance()->initialize(static_cast<int>(_gpuDevice->minorVersion));

    ///////////////////// Gather Device Properties /////////////////////

    auto findPreferredDepthFormat = [this](const VkFormat *formats, uint32_t count, VkFormat *pFormat) {
        for (uint32_t i = 0; i < count; ++i) {
            VkFormat format = formats[i];
            VkFormatProperties formatProperties;
            vkGetPhysicalDeviceFormatProperties(_gpuContext->physicalDevice, format, &formatProperties);
            // Format must support depth stencil attachment for optimal tiling
            if (formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT) {
                if (formatProperties.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT) {
                    *pFormat = format;
                    break;
                }
            }
        }
    };

    VkFormat depthFormatPriorityList[]{
        VK_FORMAT_D32_SFLOAT,
        VK_FORMAT_X8_D24_UNORM_PACK32,
        VK_FORMAT_D16_UNORM,
    };
    findPreferredDepthFormat(depthFormatPriorityList, 3, &_gpuDevice->depthFormat);

    VkFormat depthStencilFormatPriorityList[]{
        VK_FORMAT_D24_UNORM_S8_UINT,
        VK_FORMAT_D32_SFLOAT_S8_UINT,
        VK_FORMAT_D16_UNORM_S8_UINT,
    };
    findPreferredDepthFormat(depthStencilFormatPriorityList, 3, &_gpuDevice->depthStencilFormat);

    initDeviceFeature();
    initFormatFeature();

    ccstd::string compressedFmts;

    if (getFormatFeatures(Format::BC1_SRGB_ALPHA) != FormatFeature::NONE) {
        compressedFmts += "dxt ";
    }

    if (getFormatFeatures(Format::ETC2_RGBA8) != FormatFeature::NONE) {
        compressedFmts += "etc2 ";
    }

    if (getFormatFeatures(Format::ASTC_RGBA_4X4) != FormatFeature::NONE) {
        compressedFmts += "astc ";
    }

    if (getFormatFeatures(Format::PVRTC_RGBA2) != FormatFeature::NONE) {
        compressedFmts += "pvrtc ";
    }

    _gpuDevice->useMultiDrawIndirect = deviceFeatures.multiDrawIndirect;
    _gpuDevice->useDescriptorUpdateTemplate = _gpuDevice->minorVersion > 0 || checkExtension(VK_KHR_DESCRIPTOR_UPDATE_TEMPLATE_EXTENSION_NAME);
#if CC_PLATFORM == CC_PLATFORM_ANDROID
    // The Android minimal scene reads zero UBO values through descriptor templates,
    // while identical buffers render correctly with standard descriptor writes.
    // Keep the verified path for Debug and Release; this does not attribute the
    // observed difference to either the driver or the template implementation.
    _gpuDevice->useDescriptorUpdateTemplate = false;
#endif
    CC_LOG_INFO("Vulkan descriptor updates useTemplate=%u", _gpuDevice->useDescriptorUpdateTemplate ? 1U : 0U);

    if (_gpuDevice->minorVersion > 1) {
        _gpuDevice->createRenderPass2 = vkCreateRenderPass2;
    } else if (checkExtension(VK_KHR_CREATE_RENDERPASS_2_EXTENSION_NAME)) {
        _gpuDevice->createRenderPass2 = vkCreateRenderPass2KHR;
    } else {
        _gpuDevice->createRenderPass2 = vkCreateRenderPass2KHRFallback;
    }

    const VkPhysicalDeviceLimits &limits = _gpuContext->physicalDeviceProperties.limits;
    _caps.maxVertexAttributes = limits.maxVertexInputAttributes;
    _caps.maxVertexUniformVectors = limits.maxUniformBufferRange / 16;
    _caps.maxFragmentUniformVectors = limits.maxUniformBufferRange / 16;
    _caps.maxUniformBufferBindings = limits.maxDescriptorSetUniformBuffers;
    _caps.maxUniformBlockSize = limits.maxUniformBufferRange;
    _caps.maxShaderStorageBlockSize = limits.maxStorageBufferRange;
    _caps.maxShaderStorageBufferBindings = limits.maxDescriptorSetStorageBuffers;
    _caps.maxTextureUnits = limits.maxDescriptorSetSampledImages;
    _caps.maxVertexTextureUnits = limits.maxPerStageDescriptorSampledImages;
    _caps.maxColorRenderTargets = limits.maxColorAttachments;
    _caps.maxTextureSize = limits.maxImageDimension2D;
    _caps.maxCubeMapTextureSize = limits.maxImageDimensionCube;
    _caps.maxArrayTextureLayers = limits.maxImageArrayLayers;
    _caps.max3DTextureSize = limits.maxImageDimension3D;
    _caps.uboOffsetAlignment = utils::toUint(limits.minUniformBufferOffsetAlignment);
    // compute shaders
    _caps.maxComputeSharedMemorySize = limits.maxComputeSharedMemorySize;
    _caps.maxComputeWorkGroupInvocations = limits.maxComputeWorkGroupInvocations;
    _caps.maxComputeWorkGroupCount = {limits.maxComputeWorkGroupCount[0], limits.maxComputeWorkGroupCount[1], limits.maxComputeWorkGroupCount[2]};
    _caps.maxComputeWorkGroupSize = {limits.maxComputeWorkGroupSize[0], limits.maxComputeWorkGroupSize[1], limits.maxComputeWorkGroupSize[2]};
#if defined(VK_USE_PLATFORM_ANDROID_KHR)
    // UNASSIGNED-BestPractices-vkCreateComputePipelines-compute-work-group-size
    _caps.maxComputeWorkGroupInvocations = std::min(_caps.maxComputeWorkGroupInvocations, 64U);
#endif // defined(VK_USE_PLATFORM_ANDROID_KHR)
    initExtensionCapability();

    ///////////////////// Resource Initialization /////////////////////

    QueueInfo queueInfo;
    queueInfo.type = QueueType::GRAPHICS;
    _queue = createQueue(queueInfo);

    QueryPoolInfo queryPoolInfo{QueryType::OCCLUSION, DEFAULT_MAX_QUERY_OBJECTS, false};
    _queryPool = createQueryPool(queryPoolInfo);

    CommandBufferInfo cmdBuffInfo;
    cmdBuffInfo.type = CommandBufferType::PRIMARY;
    cmdBuffInfo.queue = _queue;
    _cmdBuff = createCommandBuffer(cmdBuffInfo);

    VmaAllocatorCreateInfo allocatorInfo{};
    allocatorInfo.physicalDevice = _gpuContext->physicalDevice;
    allocatorInfo.device = _gpuDevice->vkDevice;
    allocatorInfo.instance = _gpuContext->vkInstance;

    VmaVulkanFunctions vmaVulkanFunc{};
    vmaVulkanFunc.vkAllocateMemory = vkAllocateMemory;
    vmaVulkanFunc.vkBindBufferMemory = vkBindBufferMemory;
    vmaVulkanFunc.vkBindImageMemory = vkBindImageMemory;
    vmaVulkanFunc.vkCreateBuffer = vkCreateBuffer;
    vmaVulkanFunc.vkCreateImage = vkCreateImage;
    vmaVulkanFunc.vkDestroyBuffer = vkDestroyBuffer;
    vmaVulkanFunc.vkDestroyImage = vkDestroyImage;
    vmaVulkanFunc.vkFlushMappedMemoryRanges = vkFlushMappedMemoryRanges;
    vmaVulkanFunc.vkFreeMemory = vkFreeMemory;
    vmaVulkanFunc.vkGetBufferMemoryRequirements = vkGetBufferMemoryRequirements;
    vmaVulkanFunc.vkGetImageMemoryRequirements = vkGetImageMemoryRequirements;
    vmaVulkanFunc.vkGetPhysicalDeviceMemoryProperties = vkGetPhysicalDeviceMemoryProperties;
    vmaVulkanFunc.vkGetPhysicalDeviceProperties = vkGetPhysicalDeviceProperties;
    vmaVulkanFunc.vkInvalidateMappedMemoryRanges = vkInvalidateMappedMemoryRanges;
    vmaVulkanFunc.vkMapMemory = vkMapMemory;
    vmaVulkanFunc.vkUnmapMemory = vkUnmapMemory;
    vmaVulkanFunc.vkCmdCopyBuffer = vkCmdCopyBuffer;

    if (_gpuDevice->minorVersion > 0) {
        allocatorInfo.flags |= VMA_ALLOCATOR_CREATE_KHR_DEDICATED_ALLOCATION_BIT;
        vmaVulkanFunc.vkGetBufferMemoryRequirements2KHR = vkGetBufferMemoryRequirements2;
        vmaVulkanFunc.vkGetImageMemoryRequirements2KHR = vkGetImageMemoryRequirements2;
        vmaVulkanFunc.vkBindBufferMemory2KHR = vkBindBufferMemory2;
        vmaVulkanFunc.vkBindImageMemory2KHR = vkBindImageMemory2;
    } else {
        if (checkExtension(VK_KHR_DEDICATED_ALLOCATION_EXTENSION_NAME) &&
            checkExtension(VK_KHR_GET_MEMORY_REQUIREMENTS_2_EXTENSION_NAME)) {
            allocatorInfo.flags |= VMA_ALLOCATOR_CREATE_KHR_DEDICATED_ALLOCATION_BIT;
            vmaVulkanFunc.vkGetBufferMemoryRequirements2KHR = vkGetBufferMemoryRequirements2KHR;
            vmaVulkanFunc.vkGetImageMemoryRequirements2KHR = vkGetImageMemoryRequirements2KHR;
        }
        if (checkExtension(VK_KHR_BIND_MEMORY_2_EXTENSION_NAME)) {
            vmaVulkanFunc.vkBindBufferMemory2KHR = vkBindBufferMemory2KHR;
            vmaVulkanFunc.vkBindImageMemory2KHR = vkBindImageMemory2KHR;
        }
    }
    if (checkExtension(VK_EXT_MEMORY_BUDGET_EXTENSION_NAME)) {
        if (_gpuDevice->minorVersion > 0) {
            vmaVulkanFunc.vkGetPhysicalDeviceMemoryProperties2KHR = vkGetPhysicalDeviceMemoryProperties2;
        } else if (checkExtension(VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME)) {
            vmaVulkanFunc.vkGetPhysicalDeviceMemoryProperties2KHR = vkGetPhysicalDeviceMemoryProperties2KHR;
        }
    }

    allocatorInfo.pVulkanFunctions = &vmaVulkanFunc;

    const VkResult allocatorResult = vmaCreateAllocator(&allocatorInfo, &_gpuDevice->memoryAllocator);
    if (allocatorResult != VK_SUCCESS) {
        CC_LOG_ERROR("Vulkan allocator initialization failed: %d", allocatorResult);
        destroy();
        return false;
    }

    uint32_t backBufferCount = _gpuDevice->backBufferCount;
    for (uint32_t i = 0U; i < backBufferCount; i++) {
        _gpuFencePools.push_back(std::make_unique<CCVKGPUFencePool>(_gpuDevice.get()));
        _gpuRecycleBins.push_back(std::make_unique<CCVKGPURecycleBin>(_gpuDevice.get()));
        _gpuStagingBufferPools.push_back(std::make_unique<CCVKGPUStagingBufferPool>(_gpuDevice.get()));
        _gpuSemaphorePools.push_back(std::make_unique<CCVKGPUSemaphorePool>(_gpuDevice.get()));
    }

    _gpuBufferHub = std::make_unique<CCVKGPUBufferHub>(_gpuDevice.get());
    _gpuIAHub = std::make_unique<CCVKGPUInputAssemblerHub>(_gpuDevice.get());
    _gpuTransportHub = std::make_unique<CCVKGPUTransportHub>(_gpuDevice.get(), static_cast<CCVKQueue *>(_queue)->gpuQueue());
    _gpuDescriptorHub = std::make_unique<CCVKGPUDescriptorHub>(_gpuDevice.get());
    _gpuBarrierManager = std::make_unique<CCVKGPUBarrierManager>(_gpuDevice.get());
    _gpuDescriptorSetHub = std::make_unique<CCVKGPUDescriptorSetHub>(_gpuDevice.get());

    _gpuDevice->defaultSampler = cc::IntrusivePtr{ccnew CCVKGPUSampler()};
    _gpuDevice->defaultSampler->init();

    _gpuDevice->defaultTexture = cc::IntrusivePtr{ccnew CCVKGPUTexture()};
    _gpuDevice->defaultTexture->format = Format::RGBA8;
    _gpuDevice->defaultTexture->usage = TextureUsageBit::SAMPLED | TextureUsage::STORAGE;
    _gpuDevice->defaultTexture->width = _gpuDevice->defaultTexture->height = 1U;
    _gpuDevice->defaultTexture->size = formatSize(Format::RGBA8, 1U, 1U, 1U);
    _gpuDevice->defaultTexture->init();

    _gpuDevice->defaultTextureView = cc::IntrusivePtr{ccnew CCVKGPUTextureView()};
    _gpuDevice->defaultTextureView->gpuTexture = _gpuDevice->defaultTexture;
    _gpuDevice->defaultTextureView->format = Format::RGBA8;
    _gpuDevice->defaultTextureView->init();

    ThsvsImageBarrier barrier{};
    barrier.nextAccessCount = 1;
    barrier.pNextAccesses = getAccessType(AccessFlagBit::VERTEX_SHADER_READ_TEXTURE);
    barrier.image = _gpuDevice->defaultTexture->vkImage;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
    barrier.subresourceRange.layerCount = VK_REMAINING_ARRAY_LAYERS;
    const auto transition = gpuTransportHub()->checkIn(
        [&barrier](const CCVKGPUCommandBuffer *gpuCommandBuffer) {
            cmdFuncCCVKImageMemoryBarrier(gpuCommandBuffer, barrier);
        },
        true);
    if (transition.result != VK_SUCCESS) {
        destroy();
        return false;
    }

    _gpuDevice->defaultBuffer = cc::IntrusivePtr{ccnew CCVKGPUBuffer()};
    _gpuDevice->defaultBuffer->usage = BufferUsage::UNIFORM | BufferUsage::STORAGE;
    _gpuDevice->defaultBuffer->memUsage = MemoryUsage::HOST | MemoryUsage::DEVICE;
    _gpuDevice->defaultBuffer->size = _gpuDevice->defaultBuffer->stride = 16U;
    _gpuDevice->defaultBuffer->count = 1U;
    _gpuDevice->defaultBuffer->init();

    getAccessTypes(AccessFlagBit::COLOR_ATTACHMENT_WRITE, _gpuDevice->defaultColorBarrier.nextAccesses);
    cmdFuncCCVKCreateGeneralBarrier(this, &_gpuDevice->defaultColorBarrier);

    getAccessTypes(AccessFlagBit::DEPTH_STENCIL_ATTACHMENT_WRITE, _gpuDevice->defaultDepthStencilBarrier.nextAccesses);
    cmdFuncCCVKCreateGeneralBarrier(this, &_gpuDevice->defaultDepthStencilBarrier);

    _pipelineCache = std::make_unique<CCVKPipelineCache>();
    _pipelineCache->init(_gpuDevice->vkDevice);

    ///////////////////// Print Debug Info /////////////////////

    ccstd::string instanceLayers;
    ccstd::string instanceExtensions;
    ccstd::string deviceLayers;
    ccstd::string deviceExtensions;
    for (const char *layer : _gpuContext->layers) {
        instanceLayers += layer + ccstd::string(" ");
    }
    for (const char *extension : _gpuContext->extensions) {
        instanceExtensions += extension + ccstd::string(" ");
    }
    for (const char *layer : _layers) {
        deviceLayers += layer + ccstd::string(" ");
    }
    for (const char *extension : _extensions) {
        deviceExtensions += extension + ccstd::string(" ");
    }

    uint32_t apiVersion = _gpuContext->physicalDeviceProperties.apiVersion;
    _renderer = _gpuContext->physicalDeviceProperties.deviceName;
    _vendor = mapVendorName(_gpuContext->physicalDeviceProperties.vendorID);
    _version = StringUtil::format("%d.%d.%d", VK_VERSION_MAJOR(apiVersion),
                                  VK_VERSION_MINOR(apiVersion), VK_VERSION_PATCH(apiVersion));

#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
    video::upload::initialize();
#endif
    CC_LOG_INFO("Vulkan device initialized.");
    CC_LOG_INFO("RENDERER: %s", _renderer.c_str());
    CC_LOG_INFO("VENDOR: %s", _vendor.c_str());
    CC_LOG_INFO("VERSION: %s", _version.c_str());
    CC_LOG_INFO("INSTANCE_LAYERS: %s", instanceLayers.c_str());
    CC_LOG_INFO("INSTANCE_EXTENSIONS: %s", instanceExtensions.c_str());
    CC_LOG_INFO("DEVICE_LAYERS: %s", deviceLayers.c_str());
    CC_LOG_INFO("DEVICE_EXTENSIONS: %s", deviceExtensions.c_str());
    CC_LOG_INFO("COMPRESSED_FORMATS: %s", compressedFmts.c_str());

    return true;
}

void CCVKDevice::doDestroy() {
    waitAllFences();
    if (_gpuDevice && _gpuDevice->vkDevice != VK_NULL_HANDLE) {
        // Present operations may outlive the last submitted frame's fence.
        const auto idleResult = vkDeviceWaitIdle(_gpuDevice->vkDevice);
        if (idleResult == VK_ERROR_DEVICE_LOST) _gpuDevice->deviceLost = true;
        if (idleResult != VK_SUCCESS) CC_LOG_ERROR("Vulkan teardown idle failed: %d", idleResult);
    }

#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
    video::upload::shutdown();
    videoSprite::shutdown();
#endif
#if defined(_WIN32) && CC_ENABLE_VIDEO_TEXTURE
    video::d3d::shutdown();
#endif
#if CC_VIDEO_DMABUF
    video::native::shutdown();
#endif
    // Join the reader while its device and VMA allocations are still valid.
    _screenCapture.reset();
    SPIRVUtils::getInstance()->destroy();

    if (_gpuDevice) {
        _gpuDevice->readbackBuffer = nullptr;
        _gpuDevice->defaultBuffer = nullptr;
        _gpuDevice->defaultTexture = nullptr;
        _gpuDevice->defaultTextureView = nullptr;
        _gpuDevice->defaultSampler = nullptr;
    }

    CC_SAFE_DESTROY_AND_DELETE(_queryPool)
    CC_SAFE_DESTROY_AND_DELETE(_queue)
    CC_SAFE_DESTROY_AND_DELETE(_cmdBuff)

    _gpuStagingBufferPools.clear();
    _gpuFencePools.clear();

    _gpuBufferHub = nullptr;
    _gpuTransportHub = nullptr;
    _gpuSemaphorePools.clear();
    _gpuDescriptorHub = nullptr;
    _gpuBarrierManager = nullptr;
    _gpuDescriptorSetHub = nullptr;
    _gpuIAHub = nullptr;

    for (auto &recycleBin : _gpuRecycleBins) recycleBin->clear();
    _gpuStagingBufferPools.clear();
    _gpuRecycleBins.clear();
    _gpuFencePools.clear();

    if (_gpuDevice) {
        _pipelineCache.reset();

        if (_gpuDevice->memoryAllocator != VK_NULL_HANDLE) {
            VmaStats stats;
            vmaCalculateStats(_gpuDevice->memoryAllocator, &stats);
            CC_LOG_INFO("Total device memory leaked: %d bytes.", stats.total.usedBytes);
            CC_LOG_INFO("Buffer leaked: %d bytes", _memoryStatus.bufferSize);
            CC_LOG_INFO("Texture leaked: %d bytes", _memoryStatus.textureSize);
            CC_ASSERT(!_memoryStatus.bufferSize);  // Buffer memory leaked.
            CC_ASSERT(!_memoryStatus.textureSize); // Texture memory leaked.

            vmaDestroyAllocator(_gpuDevice->memoryAllocator);
            _gpuDevice->memoryAllocator = VK_NULL_HANDLE;
        }

        CC_LOG_DEBUG("Destroy command buffers: %d", _gpuDevice->_commandBufferPools.size());
        for (auto it = _gpuDevice->_commandBufferPools.begin(); it != _gpuDevice->_commandBufferPools.end(); ++it) {
            CC_SAFE_DELETE(it->second);
        }
        _gpuDevice->_commandBufferPools.clear();
        CC_LOG_DEBUG("Destroy descriptor sets: %d", _gpuDevice->_descriptorSetPools.size());
        _gpuDevice->_descriptorSetPools.clear();

        // flush retirees never destroyed by a present; must precede vkDestroyDevice,
        // since their release runs the Vulkan destroys on a still-live VkDevice
        _gpuDevice->retiredSwapchains.clear();

        if (_gpuDevice->vkDevice != VK_NULL_HANDLE) {
            CC_LOG_DEBUG("Destroy device");
            vkDestroyDevice(_gpuDevice->vkDevice, nullptr);
            _gpuDevice->vkDevice = VK_NULL_HANDLE;
        }

        _gpuDevice = nullptr;
    }

    if (_gpuContext) _gpuContext->destroy();
    _gpuContext = nullptr;
}

namespace {
ccstd::vector<VkSwapchainKHR> vkSwapchains;
ccstd::vector<uint32_t> vkSwapchainIndices;
ccstd::vector<CCVKGPUSwapchain *> gpuSwapchains;
ccstd::vector<CCVKSwapchain *> acquiredSwapchains;
ccstd::vector<VkImageMemoryBarrier> vkAcquireBarriers;
ccstd::vector<VkImageMemoryBarrier> vkPresentBarriers;

VkImageMemoryBarrier acquireBarrier{
    VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
    nullptr,
    0,
    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
    VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    VK_QUEUE_FAMILY_IGNORED,
    VK_QUEUE_FAMILY_IGNORED,
    0, // NOLINT(modernize-use-nullptr) platform dependent type
    {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
};
VkImageMemoryBarrier presentBarrier{
    VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
    nullptr,
    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
    0,
    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
    VK_QUEUE_FAMILY_IGNORED,
    VK_QUEUE_FAMILY_IGNORED,
    0, // NOLINT(modernize-use-nullptr) platform dependent type
    {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1},
};

// Dropping a recorded barrier neither consumes a binary semaphore nor returns
// the image to WSI. A previous immediate read may already own all the waits.
bool discardAcquiredImages(CCVKDevice *device, CCVKGPUQueue *queue) {
    auto &waits = queue->lastSignaledSemaphores;
    if (!waits.empty()) {
        queue->submitStageMasks.assign(waits.size() + 1, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
        VkSubmitInfo drain{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        drain.waitSemaphoreCount = utils::toUint(waits.size());
        drain.pWaitSemaphores = waits.data();
        drain.pWaitDstStageMask = queue->submitStageMasks.data();
        const auto result = device->gpuFencePool()->submit(queue->vkQueue, drain);
        if (result != VK_SUCCESS) {
            CC_LOG_ERROR("Vulkan abandoned frame drain failed: %d", result);
            return false;
        }
        waits.clear(); // Even a failed host wait must not submit these waits again.
        if (!device->waitAllFences()) return false;
    }

    // A rejected frame has already packaged both streams. Any newer
    // transport work belongs to the next frame and must not be discarded.
    if (queue->frameSubmitResult == VK_NOT_READY) {
        device->gpuTransportHub()->discard(false);
        device->gpuTransportHub()->discard(true);
    }
    // Only retire the still-live chains from this acquire. A window may
    // already have been resized or detached between the two attempts.
    for (size_t i = 0; i < gpuSwapchains.size(); ++i) {
        auto *chain = gpuSwapchains[i];
        if (device->gpuDevice()->swapchains.count(chain) && chain->vkSwapchain == vkSwapchains[i])
            acquiredSwapchains[i]->setPresentResult(VK_ERROR_OUT_OF_DATE_KHR);
    }
    return true;
}
} // namespace

void CCVKDevice::acquire(Swapchain *const *swapchains, uint32_t count) {
    auto *queue = static_cast<CCVKQueue *>(_queue);
    auto *gpuQueue = queue->gpuQueue();
    // Normally present drains this slot. Retry an unconfirmed slot wait
    // before any command pool, staging memory or semaphore can be reused.
    if (_gpuDevice->deviceLost || (gpuFencePool()->size() && !waitAllFences()) ||
        (gpuQueue->frameAcquirePending && !discardAcquiredImages(this, gpuQueue))) {
        for (uint32_t i = 0; i < count; ++i)
            static_cast<CCVKSwapchain *>(swapchains[i])->setAcquireResult(_gpuDevice->deviceLost ? VK_ERROR_DEVICE_LOST : VK_NOT_READY);
        return;
    }
    if (_screenCapture) {
        if (gpuQueue->frameAcquirePending) _screenCapture->submitted(false);
        _screenCapture->reap();
    }
    gpuQueue->frameSubmitResult = VK_NOT_READY;
    gpuQueue->lastSignaledSemaphores.clear();
    gpuQueue->currentPresentSemaphores.clear();
    vkSwapchainIndices.clear();
    gpuSwapchains.clear();
    vkSwapchains.clear();
    acquiredSwapchains.clear();
    vkAcquireBarriers.clear();
    vkPresentBarriers.clear();
    gpuQueue->frameAcquirePending = false;
    if (_onAcquire) _onAcquire->execute();
    _gpuDescriptorSetHub->flush();
    gpuSemaphorePool()->reset();

    for (uint32_t i = 0U; i < count; ++i) {
        auto *swapchain = static_cast<CCVKSwapchain *>(swapchains[i]);
        auto *gpuSwapchain = swapchain->gpuSwapchain();
        if (!gpuSwapchain || !gpuSwapchain->vkSurface) {
            swapchain->setAcquireResult(VK_ERROR_SURFACE_LOST_KHR);
            continue;
        }
        const auto previous = gpuSwapchain->lastPresentResult;
        // SUBOPTIMAL is still a usable drawable. Android may report it persistently
        // for a compositor pre-transform; rebuild on out-of-date or an explicit resize.
        if (previous == VK_NOT_READY || previous == VK_ERROR_OUT_OF_DATE_KHR ||
            previous == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT) {
            if (!swapchain->checkSwapchainStatus()) continue;
        }
        if (!swapchain->isSurfaceInitialized() || !gpuSwapchain->vkSwapchain) continue;

        uint32_t imageIndex = 0;
        VkSemaphore acquireSemaphore = gpuSemaphorePool()->alloc();
        VkResult result = vkAcquireNextImageKHR(_gpuDevice->vkDevice, gpuSwapchain->vkSwapchain, ~0ULL,
                                                acquireSemaphore, VK_NULL_HANDLE, &imageIndex);
        swapchain->setAcquireResult(result);
        if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_ERROR_FULL_SCREEN_EXCLUSIVE_MODE_LOST_EXT) {
            if (!swapchain->checkSwapchainStatus()) continue;
            acquireSemaphore = gpuSemaphorePool()->alloc();
            result = vkAcquireNextImageKHR(_gpuDevice->vkDevice, gpuSwapchain->vkSwapchain, ~0ULL,
                                           acquireSemaphore, VK_NULL_HANDLE, &imageIndex);
            swapchain->setAcquireResult(result);
        }
        if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
            CC_LOG_ERROR("Vulkan drawable acquire failed: %d", result);
            if (result == VK_ERROR_DEVICE_LOST) {
                _gpuDevice->deviceLost = true;
                for (uint32_t j = 0; j < count; ++j)
                    static_cast<CCVKSwapchain *>(swapchains[j])->setAcquireResult(result);
                return;
            }
            continue;
        }

        gpuSwapchain->curImageIndex = imageIndex;
        vkSwapchains.push_back(gpuSwapchain->vkSwapchain);
        gpuSwapchains.push_back(gpuSwapchain);
        acquiredSwapchains.push_back(swapchain);
        vkSwapchainIndices.push_back(imageIndex);
        gpuQueue->lastSignaledSemaphores.push_back(acquireSemaphore);
        gpuQueue->currentPresentSemaphores.push_back(gpuSwapchain->presentSemaphores[imageIndex]);
        gpuQueue->frameAcquirePending = true;

        gpuSwapchain->firstAcquireOfImage = !gpuSwapchain->imageInitialized[imageIndex];
        if (gpuSwapchain->firstAcquireOfImage) {
            gpuSwapchain->imageInitialized[imageIndex] = true;
            swapchain->recordInitialTransition(imageIndex);
        }
        auto acquire = acquireBarrier;
        auto present = presentBarrier;
        acquire.image = gpuSwapchain->swapchainImages[imageIndex];
        present.image = acquire.image;
        vkAcquireBarriers.push_back(acquire);
        vkPresentBarriers.push_back(present);
    }

    if (this->_options.enableBarrierDeduce && !vkSwapchains.empty()) {
        _gpuTransportHub->checkIn(
            [&](const CCVKGPUCommandBuffer *gpuCommandBuffer) {
                // Chain the layout transition to the acquire semaphore wait in CCVKQueue::submit.
                vkCmdPipelineBarrier(gpuCommandBuffer->vkCommandBuffer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                                     0, 0, nullptr, 0, nullptr, utils::toUint(vkSwapchains.size()), vkAcquireBarriers.data());
            },
            false, false);

        _gpuTransportHub->checkIn(
            [&](const CCVKGPUCommandBuffer *gpuCommandBuffer) {
                vkCmdPipelineBarrier(gpuCommandBuffer->vkCommandBuffer, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                                     0, 0, nullptr, 0, nullptr, utils::toUint(vkSwapchains.size()), vkPresentBarriers.data());
            },
            false, true);
    }
}

void CCVKDevice::recordScreenCapture(const Viewport &area, uint32_t generation, ScreenCapture consume) {
    if (!consume || _gpuDevice->deviceLost || gpuSwapchains.size() != 1 ||
        gpuSwapchains.front()->vkSwapchain != vkSwapchains.front() ||
        acquiredSwapchains.front()->getGeneration() != generation) {
        CC_LOG_ERROR("Vulkan screen capture has no matching acquired image");
        return;
    }
    try {
        if (!_screenCapture) _screenCapture = std::make_unique<CCVKScreenCapture>(_gpuDevice.get());
        _screenCapture->record(_gpuTransportHub.get(), *gpuSwapchains.front(), area, std::move(consume));
    } catch (const std::exception &error) {
        CC_LOG_ERROR("Could not prepare Vulkan screen capture: %s", error.what());
    }
}

void CCVKDevice::recordTargetCapture(void *native, const Texture *source, ScreenCapture consume) {
    if (!native || !source || !consume || _gpuDevice->deviceLost) return;
    auto *texture = static_cast<const CCVKTexture *>(source->getRaw())->gpuTexture();
    if (!texture) return;
    if (!_screenCapture) _screenCapture = std::make_unique<CCVKScreenCapture>(_gpuDevice.get());
    _screenCapture->recordTarget(static_cast<VkCommandBuffer>(native), *texture, std::move(consume));
}

void CCVKDevice::screenCaptureSubmitted(bool accepted) {
    if (_screenCapture) _screenCapture->submitted(accepted);
}

void CCVKDevice::drainScreenCaptures() {
    if (!_screenCapture) return;
    waitAllFences();
    _screenCapture->drain();
}

void CCVKDevice::present() {
    CC_PROFILE(CCVKDevicePresent);
    auto *queue = static_cast<CCVKQueue *>(_queue);
    _numDrawCalls = queue->_numDrawCalls;
    _numInstances = queue->_numInstances;
    _numTriangles = queue->_numTriangles;
    queue->_numDrawCalls = 0;
    queue->_numInstances = 0;
    queue->_numTriangles = 0;

    // Only a successful frame submission signals the render-finished
    // semaphores. Keep the acquire records for cleanup at the next acquire.
    if (_gpuDevice->deviceLost || queue->gpuQueue()->frameSubmitResult != VK_SUCCESS) {
        if (_gpuDevice->deviceLost && _screenCapture) _screenCapture->cancelWait(true);
        for (auto *swapchain : acquiredSwapchains)
            swapchain->setPresentResult(_gpuDevice->deviceLost ? VK_ERROR_DEVICE_LOST : VK_ERROR_OUT_OF_DATE_KHR);
        return;
    }
    ++_gpuDevice->frameIndex;
    if (!_gpuTransportHub->empty(false)) _gpuTransportHub->packageForFlight(false);
    if (!_gpuTransportHub->empty(true)) _gpuTransportHub->packageForFlight(true);

#if CC_SWAPPY_ENABLED
    // tripple buffer?
    // static vector<uint8_t> queueFmlIdxBuff(_gpuDevice->backBufferCount);
    // std::iota(std::begin(queueFmlIdxBuff), std::end(queueFmlIdxBuff), 0);
    SwappyVk_setQueueFamilyIndex(_gpuDevice->vkDevice, queue->gpuQueue()->vkQueue, queue->gpuQueue()->queueFamilyIndex);
    auto vkCCPresentFunc = SwappyVk_queuePresent;
#else
    auto vkCCPresentFunc = vkQueuePresentKHR;
#endif

    if (!vkSwapchains.empty()) { // don't present if not acquired
        VkPresentInfoKHR presentInfo{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        presentInfo.waitSemaphoreCount = utils::toUint(queue->gpuQueue()->lastSignaledSemaphores.size());
        presentInfo.pWaitSemaphores = queue->gpuQueue()->lastSignaledSemaphores.data();
        presentInfo.swapchainCount = utils::toUint(vkSwapchains.size());
        presentInfo.pSwapchains = vkSwapchains.data();
        presentInfo.pImageIndices = vkSwapchainIndices.data();

        ccstd::vector<VkResult> results(vkSwapchains.size(), VK_SUCCESS);
        presentInfo.pResults = results.data();
        const VkResult result = vkCCPresentFunc(queue->gpuQueue()->vkQueue, &presentInfo);
        for (uint32_t i = 0; i < acquiredSwapchains.size(); ++i) {
            // A global device/surface failure wins over an unspecified per-chain result.
            const VkResult chainResult = (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) ? results[i] : result;
            if (chainResult == VK_ERROR_DEVICE_LOST) _gpuDevice->deviceLost = true;
            acquiredSwapchains[i]->setPresentResult(chainResult);
            if (chainResult != VK_SUCCESS && chainResult != VK_SUBOPTIMAL_KHR)
                CC_LOG_ERROR("Vulkan present failed: %d", chainResult);
        }
    }
    _gpuDevice->curBackBufferIndex = (_gpuDevice->curBackBufferIndex + 1) % _gpuDevice->backBufferCount;

    VkResult fenceResult = VK_SUCCESS;
    uint32_t fenceCount = gpuFencePool()->size();
    if (fenceCount) {
        fenceResult = vkWaitForFences(_gpuDevice->vkDevice, fenceCount, gpuFencePool()->data(), VK_TRUE, UINT64_MAX);
        if (fenceResult != VK_SUCCESS) {
            if (fenceResult == VK_ERROR_DEVICE_LOST) _gpuDevice->deviceLost = true;
            if (_screenCapture) _screenCapture->cancelWait(false);
            CC_LOG_ERROR("Vulkan present fence wait failed: %d", fenceResult);
            // This wait belongs to the next slot, not the images just presented.
            if (_gpuDevice->deviceLost) {
                for (auto *swapchain : acquiredSwapchains) swapchain->setPresentResult(fenceResult);
            }
        }
    }
    acquiredSwapchains.clear();
    vkSwapchains.clear();
    gpuSwapchains.clear();
    vkSwapchainIndices.clear();

    if (fenceResult != VK_SUCCESS) {
        if (fenceResult == VK_ERROR_DEVICE_LOST) pollGpuCompletions(false);
        return;
    }

    // Resolve this slot before resetting the fences used as completion evidence.
    if (_screenCapture) _screenCapture->resolve(false);
    if (_gpuDevice->curBackBufferIndex < _gpuCompletions.size()) {
        auto &completed = _gpuCompletions[_gpuDevice->curBackBufferIndex];
        for (const auto &completion : completed) completion->store(true, std::memory_order_release);
        completed.clear();
    }
    pollGpuCompletions(false);
    gpuFencePool()->reset();
    gpuRecycleBin()->clear();
#if defined(__ANDROID__) && defined(CC_USE_VULKAN) && CC_ENABLE_VIDEO_TEXTURE
    video::upload::retire();
#endif
    gpuStagingBufferPool()->reset();
    gpuStagingBufferPool()->shrinkSize();

    // destroy swapchains retired by recreation: the fence wait above only guarantees the
    // frame backBufferCount-1 presents ago, so an entry is due once its retirement is
    // backBufferCount presents away (recreation frame's fence waited). Erasing an entry
    // destroys its old textures/views first, then the swapchain.
    if (!_gpuDevice->retiredSwapchains.empty()) {
        _gpuDevice->retiredSwapchains.erase(
            std::remove_if(_gpuDevice->retiredSwapchains.begin(), _gpuDevice->retiredSwapchains.end(),
                           [this](const CCVKGPUDevice::RetiredSwapchain &r) {
                               return r.retireFrame + _gpuDevice->backBufferCount <= _gpuDevice->frameIndex;
                           }),
            _gpuDevice->retiredSwapchains.end());
    }
}

void CCVKDevice::frameSync() {
}

void CCVKDevice::markGpuCompletion(const GpuCompletion &completion) {
    if (static_cast<CCVKQueue *>(_queue)->gpuQueue()->frameSubmitResult != VK_SUCCESS) {
        // Lifetime only. No accepted frame submission owns these resources.
        completion->store(true, std::memory_order_release);
        return;
    }
    CC_ASSERT(gpuFencePool()->size());
    _gpuCompletions.resize(_gpuFencePools.size());
    _gpuCompletions[_gpuDevice->curBackBufferIndex].push_back(completion);
}

void CCVKDevice::pollGpuCompletions(bool wait) {
    if (wait) {
        waitAllFences();
        return;
    }
    for (size_t i = 0; i < _gpuCompletions.size(); ++i) {
        auto &completions = _gpuCompletions[i];
        if (completions.empty()) continue;
        auto *pool = _gpuFencePools[i].get();
        if (!pool->size()) continue;
        const auto *fences = pool->data();
        const bool complete = std::all_of(fences, fences + pool->size(), [this](VkFence fence) {
            const auto status = vkGetFenceStatus(_gpuDevice->vkDevice, fence);
            if (status == VK_ERROR_DEVICE_LOST) _gpuDevice->deviceLost = true;
            return status == VK_SUCCESS || status == VK_ERROR_DEVICE_LOST;
        });
        if (!complete) continue;
        for (const auto &completion : completions) completion->store(true, std::memory_order_release);
        completions.clear();
    }
}

CCVKGPUFencePool *CCVKDevice::gpuFencePool() { return _gpuFencePools[_gpuDevice->curBackBufferIndex].get(); }
CCVKGPUSemaphorePool *CCVKDevice::gpuSemaphorePool() const { return _gpuSemaphorePools[_gpuDevice->curBackBufferIndex].get(); }
CCVKGPURecycleBin *CCVKDevice::gpuRecycleBin() { return _gpuRecycleBins[_gpuDevice->curBackBufferIndex].get(); }
CCVKGPUStagingBufferPool *CCVKDevice::gpuStagingBufferPool() { return _gpuStagingBufferPools[_gpuDevice->curBackBufferIndex].get(); }

bool CCVKDevice::waitAllFences() {
    static ccstd::vector<VkFence> fences;
    fences.clear();

    for (auto &fencePool : _gpuFencePools) {
        if (fencePool->size())
            fences.insert(fences.end(), fencePool->data(), fencePool->data() + fencePool->size());
    }
    if (fences.empty()) return !_gpuDevice || !_gpuDevice->deviceLost;

    auto waitResult = vkWaitForFences(_gpuDevice->vkDevice, utils::toUint(fences.size()), fences.data(), VK_TRUE, UINT64_MAX);
    const bool waited = waitResult == VK_SUCCESS;
    if (!waited) {
        if (_screenCapture) _screenCapture->cancelWait(true);
        CC_LOG_ERROR("Vulkan waitAllFences failed: %d", waitResult);
        // Idle can establish safe reclamation, but must not turn this failed
        // operation into a successful readback.
        if (waitResult != VK_ERROR_DEVICE_LOST)
            waitResult = vkDeviceWaitIdle(_gpuDevice->vkDevice);
        if (waitResult != VK_SUCCESS && waitResult != VK_ERROR_DEVICE_LOST) return false;
    }

    for (const auto &slot : _gpuCompletions)
        for (const auto &completion : slot) completion->store(true, std::memory_order_release);
    _gpuCompletions.clear();
    if (waitResult == VK_ERROR_DEVICE_LOST) _gpuDevice->deviceLost = true;
    if (_screenCapture) _screenCapture->resolve(true);
    if (_gpuDevice->deviceLost) return false;
    for (auto &fencePool : _gpuFencePools) {
        if (!fencePool->reset()) return false;
    }
    return waited;
}

CCVKGPUTransportHub::Submission CCVKGPUTransportHub::submitImmediate(const ccstd::vector<VkSemaphore> *waitSemaphores) {
    if (!_fence) {
        VkFenceCreateInfo info{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        VkFence fence = VK_NULL_HANDLE;
        const auto result = vkCreateFence(_device->vkDevice, &info, nullptr, &fence);
        if (result != VK_SUCCESS) {
            CC_LOG_ERROR("Vulkan immediate fence creation failed: %d", result);
            return {result, false};
        }
        _fence = fence;
    }

    VkSubmitInfo submitInfo{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    submitInfo.commandBufferCount = 1;
    submitInfo.pCommandBuffers = &_immCmdBuff.vkCommandBuffer;
    ccstd::vector<VkPipelineStageFlags> waitStages;
    if (waitSemaphores && !waitSemaphores->empty()) {
        submitInfo.waitSemaphoreCount = utils::toUint(waitSemaphores->size());
        submitInfo.pWaitSemaphores = waitSemaphores->data();
        // Keep one mask per wait alive through submit, plus CCVKQueue's validator padding.
        waitStages.assign(waitSemaphores->size() + 1, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
        submitInfo.pWaitDstStageMask = waitStages.data();
    }

    const auto submitResult = vkQueueSubmit(_queue->vkQueue, 1, &submitInfo, _fence);
    if (submitResult != VK_SUCCESS) {
        CC_LOG_ERROR("Vulkan immediate submission failed: %d", submitResult);
        if (submitResult == VK_ERROR_DEVICE_LOST) {
            // Unlike a rejected allocation, device loss gives no guarantee that
            // the queue was untouched. Drain for lifetime only, never retry its waits.
            const auto idleResult = vkDeviceWaitIdle(_device->vkDevice);
            if (idleResult != VK_SUCCESS && idleResult != VK_ERROR_DEVICE_LOST)
                CC_LOG_ERROR("Vulkan device drain after immediate submission failed: %d", idleResult);
            return {submitResult, true};
        }
        return {submitResult, false};
    }

    const auto waitResult = vkWaitForFences(_device->vkDevice, 1, &_fence, VK_TRUE, DEFAULT_TIMEOUT);
    if (waitResult != VK_SUCCESS) {
        CC_LOG_ERROR("Vulkan immediate fence wait failed: %d", waitResult);
        if (waitResult != VK_ERROR_DEVICE_LOST)
            CCVKDevice::getInstance()->gpuFencePool()->deferImmediate(_fence);
        return {waitResult, true};
    }

    const auto resetResult = vkResetFences(_device->vkDevice, 1, &_fence);
    if (resetResult != VK_SUCCESS) {
        // Execution is complete, but this fence cannot be submitted again.
        CC_LOG_ERROR("Vulkan immediate fence reset failed: %d", resetResult);
        vkDestroyFence(_device->vkDevice, _fence, nullptr);
        _fence = VK_NULL_HANDLE;
    }
    return {resetResult, true};
}

void CCVKDevice::initDeviceFeature() {
    _features[toNumber(Feature::ELEMENT_INDEX_UINT)] = true;
    _features[toNumber(Feature::INSTANCED_ARRAYS)] = true;
    _features[toNumber(Feature::MULTIPLE_RENDER_TARGETS)] = true;
    _features[toNumber(Feature::BLEND_MINMAX)] = true;
    _features[toNumber(Feature::COMPUTE_SHADER)] = true;
    _features[toNumber(Feature::INPUT_ATTACHMENT_BENEFIT)] = true;
    _features[toNumber(Feature::SUBPASS_COLOR_INPUT)] = true;
    _features[toNumber(Feature::SUBPASS_DEPTH_STENCIL_INPUT)] = true;
    _features[toNumber(Feature::RASTERIZATION_ORDER_NOCOHERENT)] = true;
    _features[toNumber(Feature::MULTI_SAMPLE_RESOLVE_DEPTH_STENCIL)] = checkExtension("VK_KHR_depth_stencil_resolve");

    _gpuContext->debugReport =
        _gpuContext->checkExtension(VK_EXT_DEBUG_REPORT_EXTENSION_NAME) &&
        checkExtension(VK_EXT_DEBUG_MARKER_EXTENSION_NAME) &&
        (vkCmdDebugMarkerBeginEXT != nullptr) &&
        (vkCmdDebugMarkerInsertEXT != nullptr) &&
        (vkCmdDebugMarkerEndEXT != nullptr);
    _gpuContext->debugUtils =
        _gpuContext->checkExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME) &&
        (vkCmdBeginDebugUtilsLabelEXT != nullptr) &&
        (vkCmdInsertDebugUtilsLabelEXT != nullptr) &&
        (vkCmdEndDebugUtilsLabelEXT != nullptr);
}

void CCVKDevice::initFormatFeature() {
    const bool supportsPVRTC = checkExtension(VK_IMG_FORMAT_PVRTC_EXTENSION_NAME);
    const auto formatLen = static_cast<size_t>(Format::COUNT);
    VkFormatProperties properties = {};
    VkFormat format = {};
    VkFormatFeatureFlags formatFeature = {};
    for (uint32_t i = toNumber(Format::R8); i < formatLen; ++i) {
        if (static_cast<Format>(i) == Format::ETC_RGB8) continue;
        if (!supportsPVRTC && i >= toNumber(Format::PVRTC_RGB2) && i <= toNumber(Format::PVRTC2_4BPP)) continue;
        format = mapVkFormat(static_cast<Format>(i), _gpuDevice.get());
        vkGetPhysicalDeviceFormatProperties(_gpuContext->physicalDevice, format, &properties);

        // render buffer support
        formatFeature = VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT | VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
        if (properties.optimalTilingFeatures & formatFeature) {
            _formatFeatures[i] |= FormatFeature::RENDER_TARGET;
        }
        // texture storage support
        formatFeature = VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT;
        if (properties.optimalTilingFeatures & formatFeature) {
            _formatFeatures[i] |= FormatFeature::STORAGE_TEXTURE;
        }
        // sampled render target support
        formatFeature = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        if (properties.optimalTilingFeatures & formatFeature) {
            _formatFeatures[i] |= FormatFeature::SAMPLED_TEXTURE;
        }
        // Query the exact combination used by ordinary RGBA8 Texture2D images once
        // per device. Keep sampling available even if adding TRANSFER_SRC would fail.
        if (i == toNumber(Format::RGBA8)) {
            constexpr auto usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
            VkImageFormatProperties limits{};
            const auto maxDimension = _gpuContext->physicalDeviceProperties.limits.maxImageDimension2D;
            if (vkGetPhysicalDeviceImageFormatProperties(_gpuContext->physicalDevice, format, VK_IMAGE_TYPE_2D,
                                                         VK_IMAGE_TILING_OPTIMAL, usage, 0, &limits) == VK_SUCCESS &&
                (limits.sampleCounts & VK_SAMPLE_COUNT_1_BIT) &&
                limits.maxExtent.width >= maxDimension && limits.maxExtent.height >= maxDimension) {
                _formatFeatures[i] |= FormatFeature::SAMPLED_TEXTURE_READBACK;
            }
        }
        // linear filter support
        formatFeature = VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT;
        if (properties.optimalTilingFeatures & formatFeature) {
            _formatFeatures[i] |= FormatFeature::LINEAR_FILTER;
        }
        // vertex attribute support
        formatFeature = VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT;
        if (properties.bufferFeatures & formatFeature) {
            _formatFeatures[i] |= FormatFeature::VERTEX_ATTRIBUTE;
        }
        // shading reate support
        formatFeature = VK_FORMAT_FEATURE_FRAGMENT_SHADING_RATE_ATTACHMENT_BIT_KHR;
        if (properties.optimalTilingFeatures & formatFeature) {
            _formatFeatures[i] |= FormatFeature ::SHADING_RATE;
        }
    }
}

void CCVKDevice::initExtensionCapability() {
    _caps.supportVariableRateShading = checkExtension(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
    _caps.supportVariableRateShading &= _gpuContext->physicalDeviceFragmentShadingRateFeatures.pipelineFragmentShadingRate &&
                                        _gpuContext->physicalDeviceFragmentShadingRateFeatures.attachmentFragmentShadingRate;
    _caps.supportVariableRateShading &= hasFlag(_formatFeatures[static_cast<uint32_t>(Format::R8UI)], FormatFeatureBit::SHADING_RATE);

    _caps.supportSubPassShading = checkExtension(VK_HUAWEI_SUBPASS_SHADING_EXTENSION_NAME);
}

CommandBuffer *CCVKDevice::createCommandBuffer(const CommandBufferInfo & /*info*/, bool /*hasAgent*/) {
    return ccnew CCVKCommandBuffer;
}

Queue *CCVKDevice::createQueue() {
    return ccnew CCVKQueue;
}

QueryPool *CCVKDevice::createQueryPool() {
    return ccnew CCVKQueryPool;
}

Swapchain *CCVKDevice::createSwapchain() {
    return ccnew CCVKSwapchain;
}

Buffer *CCVKDevice::createBuffer() {
    return ccnew CCVKBuffer;
}

Texture *CCVKDevice::createTexture() {
    return ccnew CCVKTexture;
}

Shader *CCVKDevice::createShader() {
    return ccnew CCVKShader;
}

InputAssembler *CCVKDevice::createInputAssembler() {
    return ccnew CCVKInputAssembler;
}

RenderPass *CCVKDevice::createRenderPass() {
    return ccnew CCVKRenderPass;
}

Framebuffer *CCVKDevice::createFramebuffer() {
    return ccnew CCVKFramebuffer;
}

DescriptorSet *CCVKDevice::createDescriptorSet() {
    return ccnew CCVKDescriptorSet;
}

DescriptorSetLayout *CCVKDevice::createDescriptorSetLayout() {
    return ccnew CCVKDescriptorSetLayout;
}

PipelineLayout *CCVKDevice::createPipelineLayout() {
    return ccnew CCVKPipelineLayout;
}

PipelineState *CCVKDevice::createPipelineState() {
    return ccnew CCVKPipelineState;
}

Sampler *CCVKDevice::createSampler(const SamplerInfo &info) {
    return ccnew CCVKSampler(info);
}

GeneralBarrier *CCVKDevice::createGeneralBarrier(const GeneralBarrierInfo &info) {
    return ccnew CCVKGeneralBarrier(info);
}

TextureBarrier *CCVKDevice::createTextureBarrier(const TextureBarrierInfo &info) {
    return ccnew CCVKTextureBarrier(info);
}

BufferBarrier *CCVKDevice::createBufferBarrier(const BufferBarrierInfo &info) {
    return ccnew CCVKBufferBarrier(info);
}

void CCVKDevice::copyBuffersToTexture(const uint8_t *const *buffers, Texture *dst, const BufferTextureCopy *regions, uint32_t count) {
    CC_PROFILE(CCVKDeviceCopyBuffersToTexture);
    gpuTransportHub()->checkIn([this, buffers, dst, regions, count](CCVKGPUCommandBuffer *gpuCommandBuffer) {
        cmdFuncCCVKCopyBuffersToTexture(this, buffers, static_cast<CCVKTexture *>(dst)->gpuTexture(), regions, count, gpuCommandBuffer);
    });
}

// The swapchain is acquired/presented in BGRA order (see CCVKSwapchain::doInit ->
// VK_FORMAT_B8G8R8A8_UNORM), but every readback consumer in the engine expects RGBA8 bytes:
// PixelBufferDescriptor carries no format (renderer/backend/PixelBufferDescriptor.h) and
// Image::initWithRawData hardcodes RGBA8 (platform/Image.cpp) before saveImageToPNG writes
// each pixel's first three bytes as R, G, B. Without this swap a captured PNG has red and blue
// exchanged. The legacy Metal backend normalizes MTLPixelFormatBGRA8Unorm the same way in
// UtilsMTL::swizzleImage().
static void swizzleBGRA8ToRGBA8(uint8_t *data, uint32_t sizeInBytes) {
    // One 32-bit texel per iteration for the buffers the engine actually passes (a vector or
    // operator new buffer, hence 4-byte aligned); the byte-wise loop covers any other caller.
    // A BGRA8 region is always a multiple of 4 bytes, so the fast path covers it entirely.
    // The 32-bit masks below are little-endian specific (B|G<<8|R<<16|A<<24); a big-endian
    // host falls back to the byte-wise loop, which is byte-order agnostic.
    if (!CC_HOST_IS_BIG_ENDIAN && (reinterpret_cast<uintptr_t>(data) & (sizeof(uint32_t) - 1U)) == 0U) {
        uint32_t *texels = reinterpret_cast<uint32_t *>(data);
        const uint32_t texelCount = sizeInBytes / 4U;
        for (uint32_t i = 0U; i < texelCount; ++i) {
            const uint32_t texel = texels[i];
            texels[i] = (texel & 0xFF00FF00U) | ((texel & 0x00FF0000U) >> 16U) | ((texel & 0x000000FFU) << 16U);
        }
    } else {
        for (uint32_t offset = 0U; offset + 3U < sizeInBytes; offset += 4U) {
            const uint8_t b = data[offset];
            data[offset] = data[offset + 2U];
            data[offset + 2U] = b;
        }
    }
}

bool CCVKDevice::copyTextureToBuffers(Texture *srcTexture, uint8_t *const *buffers, const BufferTextureCopy *regions, uint32_t count) {
    CC_PROFILE(CCVKDeviceCopyTextureToBuffers);
    if (!srcTexture || !count || !buffers || !regions || _gpuDevice->deviceLost) return false;
    // After rejection neither stale pixels nor a first-acquire zero fill
    // may be published as that frame's result. A new acquire resets this.
    auto *queue = static_cast<CCVKQueue *>(_queue);
    if (queue->gpuQueue()->frameSubmitResult < VK_SUCCESS) return false;
    auto *gpuTexture = static_cast<const CCVKTexture *>(srcTexture)->gpuTexture();
    if (!gpuTexture || gpuTexture->samples != SampleCount::X1 ||
        gpuTexture->aspectMask != VK_IMAGE_ASPECT_COLOR_BIT) return false;

    // Check the native source, not the proxy's creation request. Swapchain
    // transfer support is negotiated with the surface. Imported images only
    // have the usages explicitly guaranteed by their owner.
    if (gpuTexture->swapchain) {
        const auto *swapchain = gpuTexture->swapchain;
        if (!(swapchain->createInfo.imageUsage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) ||
            swapchain->curImageIndex >= gpuTexture->swapchainVkImages.size()) return false;
    } else {
        const bool imported = hasAnyFlags(gpuTexture->flags, TextureFlagBit::EXTERNAL_NORMAL | TextureFlagBit::EXTERNAL_OES);
        // A VkImage handle and usage flags do not identify the current layout.
        // An owner handing off populated data must first submit a full-range
        // texture barrier with the actual previous access, or populate through
        // gfx. Starting a readback at UNDEFINED would discard its input.
        if (imported && gpuTexture->currentAccessTypes.empty()) return false;
        const auto flags = imported ? TextureFlagBit::NONE : gpuTexture->flags;
        if (!gpuTexture->vkImage || !(mapVkImageUsageFlags(gpuTexture->usage, flags) & VK_IMAGE_USAGE_TRANSFER_SRC_BIT))
            return false;
    }

    uint32_t totalSize = 0U;
    Format format = srcTexture->getFormat();
    ccstd::vector<std::pair<uint32_t, uint32_t>> regionOffsetSizes(count);
    for (size_t i = 0U; i < count; ++i) {
        const BufferTextureCopy &region = regions[i];
        uint32_t w = region.buffStride > 0 ? region.buffStride : region.texExtent.width;
        uint32_t h = region.buffTexHeight > 0 ? region.buffTexHeight : region.texExtent.height;
        const auto &offset = region.texOffset;
        const auto &extent = region.texExtent;
        const auto &subres = region.texSubres;
        if (!buffers[i] || !extent.width || !extent.height || !extent.depth ||
            offset.x < 0 || offset.y < 0 || offset.z < 0 ||
            subres.mipLevel >= gpuTexture->mipLevels || subres.layerCount != 1 ||
            subres.baseArrayLayer >= gpuTexture->arrayLayers || w < extent.width || h < extent.height ||
            region.buffOffset != 0) return false;
        const auto fits = [&](uint32_t start, uint32_t length, uint32_t dimension) {
            const uint32_t limit = std::max(1U, dimension >> subres.mipLevel);
            return start < limit && length <= limit - start;
        };
        if (!fits(offset.x, extent.width, gpuTexture->width) || !fits(offset.y, extent.height, gpuTexture->height) ||
            !fits(offset.z, extent.depth, gpuTexture->depth)) return false;
        const auto &info = GFX_FORMAT_INFOS[toNumber(format)];
        if (!info.isCompressed && (!info.size || w > UINT32_MAX / info.size / h / extent.depth)) return false;
        uint32_t regionSize = formatSize(format, w, h, extent.depth);
        if (!regionSize || regionSize > UINT32_MAX - totalSize) return false;
        regionOffsetSizes[i] = {totalSize, regionSize};
        totalSize += regionSize;
    }

    // An immediate read runs before the frame's recorded UNDEFINED -> PRESENT
    // transition. There are no previous pixels on first acquire. Leave the
    // semaphore for the frame submit and return a defined, empty capture.
    if (gpuTexture->swapchain && gpuTexture->aspectMask == VK_IMAGE_ASPECT_COLOR_BIT &&
        queue->gpuQueue()->frameAcquirePending && gpuTexture->swapchain->firstAcquireOfImage) {
        for (uint32_t i = 0; i < count; ++i) {
            memset(buffers[i], 0, regionOffsetSizes[i].second);
        }
        return true;
    }

    // Drain earlier draws and any unconfirmed immediate copy before reusing its staging memory.
    if (!waitAllFences()) return false;

    // The immediate submission and the host copy finish before the next readback.
    // Grow lazily, keeping at most one staging chunk. Large captures stay transient.
    auto stagingBuffer = _gpuDevice->readbackBuffer;
    if (!stagingBuffer || stagingBuffer->range < totalSize) {
        const bool cacheable = totalSize <= CCVKGPUStagingBufferPool::CHUNK_SIZE;
        const uint32_t capacity = cacheable ? std::bit_ceil(totalSize) : totalSize;
        auto buffer = cc::IntrusivePtr{ccnew CCVKGPUBuffer};
        buffer->size = capacity;
        buffer->usage = BufferUsage::TRANSFER_DST;
        buffer->memUsage = MemoryUsage::HOST;
        buffer->isReadback = true;
        buffer->init();
        if (!buffer->mappedData) return false;

        stagingBuffer = cc::IntrusivePtr{ccnew CCVKGPUBufferView};
        stagingBuffer->gpuBuffer = std::move(buffer);
        stagingBuffer->range = capacity;
        if (cacheable) _gpuDevice->readbackBuffer = stagingBuffer;
    }

    // Keep the acquire waits on rejection. After submission the queue owns
    // them, even if the host times out before the copy completes.
    const auto &acquireSemaphores = queue->gpuQueue()->lastSignaledSemaphores;
    const auto *waitSemaphores =
        (queue->gpuQueue()->frameAcquirePending && !acquireSemaphores.empty()) ? &acquireSemaphores : nullptr;

    ThsvsAccessType restingAccess = THSVS_ACCESS_NONE;
    const auto submission = _gpuTransportHub->checkIn(
        [&](CCVKGPUCommandBuffer *cmdBuffer) {
            restingAccess = cmdFuncCCVKCopyTextureToBuffers(gpuTexture, stagingBuffer, regions, count, cmdBuffer);
        },
        true, false, waitSemaphores);

    if (!submission.submitted) return false;
    if (waitSemaphores) queue->gpuQueue()->lastSignaledSemaphores.clear();
    if (_gpuDevice->deviceLost) return false;

    // Publish the recorded layout only once the commands are on the queue.
    gpuTexture->transferAccess = restingAccess == THSVS_ACCESS_NONE ? THSVS_ACCESS_TRANSFER_READ : THSVS_ACCESS_NONE;
    gpuTexture->currentAccessTypes.assign(1, restingAccess == THSVS_ACCESS_NONE ? THSVS_ACCESS_TRANSFER_READ : restingAccess);
    _gpuBarrierManager->checkIn(gpuTexture);
    if (submission.result != VK_SUCCESS) {
        if (gpuFencePool()->hasPendingImmediate())
            gpuFencePool()->retainReadback(gpuTexture, stagingBuffer);
        return false;
    }

    // Give the bytes back in the channel order the engine's readback consumers expect:
    // BGRA8 sources (i.e. the swapchain color texture) are handed over as RGBA8.
    const bool needsSwizzle = format == Format::BGRA8;

    for (uint32_t i = 0; i < count; ++i) {
        uint32_t regionOffset = 0;
        uint32_t regionSize = 0;
        std::tie(regionOffset, regionSize) = regionOffsetSizes[i];
        memcpy(buffers[i], stagingBuffer->mappedData() + regionOffset, regionSize);
        if (needsSwizzle) {
            swizzleBGRA8ToRGBA8(buffers[i], regionSize);
        }
    }
    return true;
}

void CCVKDevice::getQueryPoolResults(QueryPool *queryPool) {
    CC_PROFILE(CCVKDeviceGetQueryPoolResults);
    auto *vkQueryPool = static_cast<CCVKQueryPool *>(queryPool);
    auto queryCount = static_cast<uint32_t>(vkQueryPool->_ids.size());
    CC_ASSERT(queryCount <= vkQueryPool->getMaxQueryObjects());

    const bool bWait = queryPool->getForceWait();
    uint32_t width = bWait ? 1U : 2U;
    uint64_t stride = sizeof(uint64_t) * width;
    VkQueryResultFlagBits flag = bWait ? VK_QUERY_RESULT_WAIT_BIT : VK_QUERY_RESULT_WITH_AVAILABILITY_BIT;
    ccstd::vector<uint64_t> results(queryCount * width, 0);

    if (queryCount > 0U) {
        VkResult result = vkGetQueryPoolResults(
            gpuDevice()->vkDevice,
            vkQueryPool->_gpuQueryPool->vkPool,
            0,
            queryCount,
            static_cast<size_t>(queryCount * stride),
            results.data(),
            stride,
            VK_QUERY_RESULT_64_BIT | flag);
        CC_ASSERT(result == VK_SUCCESS || result == VK_NOT_READY);
    }

    ccstd::unordered_map<uint32_t, uint64_t> mapResults;
    for (auto queryId = 0U; queryId < queryCount; queryId++) {
        uint32_t offset = queryId * width;
        if (bWait || results[offset + 1] > 0) {
            uint32_t id = vkQueryPool->_ids[queryId];
            auto iter = mapResults.find(id);
            if (iter != mapResults.end()) {
                iter->second += results[offset];
            } else {
                mapResults[id] = results[offset];
            }
        }
    }

    {
        std::lock_guard<std::mutex> lock(vkQueryPool->_mutex);
        vkQueryPool->_results = std::move(mapResults);
    }
}

//////////////////////////// Function Fallbacks /////////////////////////////////////////

static VkResult VKAPI_PTR vkCreateRenderPass2KHRFallback(
    VkDevice device,
    const VkRenderPassCreateInfo2 *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkRenderPass *pRenderPass) {
    static ccstd::vector<VkAttachmentDescription> attachmentDescriptions;
    static ccstd::vector<VkSubpassDescription> subpassDescriptions;
    static ccstd::vector<VkAttachmentReference> attachmentReferences;
    static ccstd::vector<VkSubpassDependency> subpassDependencies;
    static ccstd::vector<size_t> inputs;
    static ccstd::vector<size_t> colors;
    static ccstd::vector<size_t> resolves;
    static ccstd::vector<size_t> depths;

    attachmentDescriptions.resize(pCreateInfo->attachmentCount);
    for (uint32_t i = 0; i < pCreateInfo->attachmentCount; ++i) {
        VkAttachmentDescription &desc{attachmentDescriptions[i]};
        const VkAttachmentDescription2 &desc2{pCreateInfo->pAttachments[i]};
        desc.flags = desc2.flags;
        desc.format = desc2.format;
        desc.samples = desc2.samples;
        desc.loadOp = desc2.loadOp;
        desc.storeOp = desc2.storeOp;
        desc.stencilLoadOp = desc2.stencilLoadOp;
        desc.stencilStoreOp = desc2.stencilStoreOp;
        desc.initialLayout = desc2.initialLayout;
        desc.finalLayout = desc2.finalLayout;
    }

    subpassDescriptions.resize(pCreateInfo->subpassCount);
    attachmentReferences.clear();
    inputs.assign(pCreateInfo->subpassCount, std::numeric_limits<size_t>::max());
    colors.assign(pCreateInfo->subpassCount, std::numeric_limits<size_t>::max());
    resolves.assign(pCreateInfo->subpassCount, std::numeric_limits<size_t>::max());
    depths.assign(pCreateInfo->subpassCount, std::numeric_limits<size_t>::max());
    for (uint32_t i = 0; i < pCreateInfo->subpassCount; ++i) {
        const VkSubpassDescription2 &desc2{pCreateInfo->pSubpasses[i]};
        if (desc2.inputAttachmentCount) {
            inputs[i] = attachmentReferences.size();
            for (uint32_t j = 0; j < desc2.inputAttachmentCount; ++j) {
                attachmentReferences.push_back({desc2.pInputAttachments[j].attachment, desc2.pInputAttachments[j].layout});
            }
        }
        if (desc2.colorAttachmentCount) {
            colors[i] = attachmentReferences.size();
            for (uint32_t j = 0; j < desc2.colorAttachmentCount; ++j) {
                attachmentReferences.push_back({desc2.pColorAttachments[j].attachment, desc2.pColorAttachments[j].layout});
            }
            if (desc2.pResolveAttachments) {
                resolves[i] = attachmentReferences.size();
                for (uint32_t j = 0; j < desc2.colorAttachmentCount; ++j) {
                    attachmentReferences.push_back({desc2.pResolveAttachments[j].attachment, desc2.pResolveAttachments[j].layout});
                }
            }
        }
        if (desc2.pDepthStencilAttachment) {
            depths[i] = attachmentReferences.size();
            attachmentReferences.push_back({desc2.pDepthStencilAttachment->attachment, desc2.pDepthStencilAttachment->layout});
        }
    }
    for (uint32_t i = 0; i < pCreateInfo->subpassCount; ++i) {
        VkSubpassDescription &desc{subpassDescriptions[i]};
        const VkSubpassDescription2 &desc2{pCreateInfo->pSubpasses[i]};
        desc.flags = desc2.flags;
        desc.pipelineBindPoint = desc2.pipelineBindPoint;
        desc.inputAttachmentCount = desc2.inputAttachmentCount;
        desc.pInputAttachments = inputs[i] > attachmentReferences.size() ? nullptr : &attachmentReferences[inputs[i]];
        desc.colorAttachmentCount = desc2.colorAttachmentCount;
        desc.pColorAttachments = colors[i] > attachmentReferences.size() ? nullptr : &attachmentReferences[colors[i]];
        desc.pResolveAttachments = resolves[i] > attachmentReferences.size() ? nullptr : &attachmentReferences[resolves[i]];
        desc.pDepthStencilAttachment = depths[i] > attachmentReferences.size() ? nullptr : &attachmentReferences[depths[i]];
        desc.preserveAttachmentCount = desc2.preserveAttachmentCount;
        desc.pPreserveAttachments = desc2.pPreserveAttachments;
    }

    subpassDependencies.resize(pCreateInfo->dependencyCount);
    for (uint32_t i = 0; i < pCreateInfo->dependencyCount; ++i) {
        VkSubpassDependency &desc{subpassDependencies[i]};
        const VkSubpassDependency2 &desc2{pCreateInfo->pDependencies[i]};
        desc.srcSubpass = desc2.srcSubpass;
        desc.dstSubpass = desc2.dstSubpass;
        desc.srcStageMask = desc2.srcStageMask;
        desc.dstStageMask = desc2.dstStageMask;
        desc.srcAccessMask = desc2.srcAccessMask;
        desc.dstAccessMask = desc2.dstAccessMask;
        desc.dependencyFlags = desc2.dependencyFlags;
    }

    VkRenderPassCreateInfo renderPassCreateInfo{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};
    renderPassCreateInfo.attachmentCount = utils::toUint(attachmentDescriptions.size());
    renderPassCreateInfo.pAttachments = attachmentDescriptions.data();
    renderPassCreateInfo.subpassCount = utils::toUint(subpassDescriptions.size());
    renderPassCreateInfo.pSubpasses = subpassDescriptions.data();
    renderPassCreateInfo.dependencyCount = utils::toUint(subpassDependencies.size());
    renderPassCreateInfo.pDependencies = subpassDependencies.data();

    return vkCreateRenderPass(device, &renderPassCreateInfo, pAllocator, pRenderPass);
}

SampleCount CCVKDevice::getMaxSampleCount(Format format, TextureUsage usage, TextureFlags flags) const {
    auto vkFormat = mapVkFormat(format, gpuDevice());
    auto usages = mapVkImageUsageFlags(usage, flags);

    VkImageFormatProperties imageFormatProperties = {};
    vkGetPhysicalDeviceImageFormatProperties(_gpuContext->physicalDevice, vkFormat, VK_IMAGE_TYPE_2D,
        VK_IMAGE_TILING_OPTIMAL, usages, 0, &imageFormatProperties);

    if (imageFormatProperties.sampleCounts & VK_SAMPLE_COUNT_64_BIT) return SampleCount::X64;
    if (imageFormatProperties.sampleCounts & VK_SAMPLE_COUNT_32_BIT) return SampleCount::X32;
    if (imageFormatProperties.sampleCounts & VK_SAMPLE_COUNT_16_BIT) return SampleCount::X16;
    if (imageFormatProperties.sampleCounts & VK_SAMPLE_COUNT_8_BIT)  return SampleCount::X8;
    if (imageFormatProperties.sampleCounts & VK_SAMPLE_COUNT_4_BIT)  return SampleCount::X4;
    if (imageFormatProperties.sampleCounts & VK_SAMPLE_COUNT_2_BIT)  return SampleCount::X2;

    return SampleCount::X1;
}

} // namespace gfx
} // namespace cc
