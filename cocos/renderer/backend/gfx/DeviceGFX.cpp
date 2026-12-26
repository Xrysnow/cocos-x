#include "DeviceGFX.h"
#if defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE
#include "video/apple/VTShader.h"
#endif
#include "RenderPipelineGFX.h"
#include "BufferGFX.h"
#include "ShaderModuleGFX.h"
#include "CommandBufferGFX.h"
#include "TextureGFX.h"
#include "DepthStencilStateGFX.h"
#include "ProgramGFX.h"
#include "DeviceInfoGFX.h"
#include "RenderTargetGFX.h"
#include "UtilsGFX.h"
#include "base/Configuration.h"
#include "renderer/backend/GraphicsInfo.h"
#include "renderer/ccShaders.h"
#include "video/NativeOutput.h"
#if CC_VIDEO_DMABUF
#include "video/apple/VTShader.h"
#elif defined(__ANDROID__) && CC_VIDEO_NATIVE_OUTPUT
#include "video/android/AhbShader.h"
#endif
#include "gfx/backend/gfx-agent/DeviceAgent.h"
#include "gfx/backend/gfx-base/GFXUtil.h"
#include <algorithm>

static cc::backend::DeviceGFX* DeviceGFXInstance = nullptr;
static std::vector<cc::backend::CommandBufferGFX*> SurfaceCommandBuffers;

CC_BACKEND_BEGIN

Device* Device::getInstance()
{
    if (!DeviceGFXInstance)
        DeviceGFXInstance = cc::IntrusivePtr{new DeviceGFX()}.detach();
    return DeviceGFXInstance;
}

DeviceGFX* DeviceGFX::getInstance()
{
    return static_cast<DeviceGFX*>(Device::getInstance());
}

void DeviceGFX::setSwapchainInfo(void* windowHandle, bool vsync, uint32_t width, uint32_t height,
                               void* nativeRenderSurface)
{
    const auto instance = (DeviceGFX*)getInstance();
    CC_ASSERT(instance);
    if (instance)
    {
        instance->windowHandle = windowHandle;
        instance->nativeRenderSurface = nativeRenderSurface;
        instance->vsync        = vsync;
        instance->width        = width;
        instance->height       = height;
    }
}

void DeviceGFX::setVsync(bool enabled)
{
    getInstance()->vsync = enabled;
}

void DeviceGFX::registerCommandBuffer(CommandBufferGFX* commandBuffer)
{
    SurfaceCommandBuffers.push_back(commandBuffer);
}

void DeviceGFX::unregisterCommandBuffer(CommandBufferGFX* commandBuffer)
{
    SurfaceCommandBuffers.erase(std::remove(SurfaceCommandBuffers.begin(), SurfaceCommandBuffers.end(), commandBuffer),
                               SurfaceCommandBuffers.end());
}

void DeviceGFX::shutdownSurface()
{
    for (auto* commandBuffer : SurfaceCommandBuffers)
        commandBuffer->shutdownSurface();
    if (DeviceGFXInstance)
    {
        DeviceGFXInstance->windowHandle = nullptr;
        DeviceGFXInstance->nativeRenderSurface = nullptr;
        DeviceGFXInstance->width = DeviceGFXInstance->height = 0;
    }
}

bool DeviceGFX::isAvailable()
{
    return cc::gfx::Device::getInstance() != nullptr;
}

bool DeviceGFX::detachSurface()
{
    bool ready = true;
    for (auto* commandBuffer : SurfaceCommandBuffers)
        ready = commandBuffer->detachSurface() && ready;
    if (DeviceGFXInstance)
    {
        DeviceGFXInstance->windowHandle = nullptr;
        DeviceGFXInstance->nativeRenderSurface = nullptr;
        DeviceGFXInstance->width = DeviceGFXInstance->height = 0;
    }
    return ready;
}

bool DeviceGFX::attachSurface(void* window, uint32_t w, uint32_t h)
{
    if (!window || !w || !h || !DeviceGFXInstance || hasDeviceLost())
        return false;
    bool ready = true;
    for (auto* commandBuffer : SurfaceCommandBuffers)
        ready = commandBuffer->attachSurface(window, w, h) && ready;
    if (!ready)
    {
        detachSurface();
        return false;
    }
    setSwapchainInfo(window, DeviceGFXInstance->vsync, w, h);
    return ready;
}

bool DeviceGFX::resizeSurface(uint32_t w, uint32_t h)
{
    if (!DeviceGFXInstance || !DeviceGFXInstance->windowHandle || hasDeviceLost())
        return false;
    DeviceGFXInstance->width = w;
    DeviceGFXInstance->height = h;
    bool ready = w && h;
    for (auto* commandBuffer : SurfaceCommandBuffers)
        ready = commandBuffer->resizeSurface(w, h) && ready;
    return ready;
}

bool DeviceGFX::hasDeviceLost()
{
    return std::any_of(SurfaceCommandBuffers.begin(), SurfaceCommandBuffers.end(),
        [](CommandBufferGFX* cb) { return cb->hasDeviceLost(); });
}

bool DeviceGFX::hasSurfaceFailed()
{
    return std::any_of(SurfaceCommandBuffers.begin(), SurfaceCommandBuffers.end(),
        [](CommandBufferGFX* cb) { return cb->hasSurfaceFailed(); });
}

uint64_t DeviceGFX::getPresentCount()
{
    uint64_t count = 0;
    for (auto* commandBuffer : SurfaceCommandBuffers)
        count += commandBuffer->getPresentCount();
    return count;
}

void DeviceGFX::destroy()
{
    resetGraphicsInfo();
    delete DeviceGFXInstance;
    DeviceGFXInstance = nullptr;
    RenderTargetGFX::destroyRenderPassCache();
    if (auto* device = cc::gfx::Device::getInstance())
    {
        device->destroy();
        delete device;
    }
}

DeviceGFX::API DeviceGFX::getAPI()
{
    using GfxAPI = cc::gfx::API;
    static_assert(UNKNOWN == 0 && static_cast<API>(GfxAPI::UNKNOWN) == UNKNOWN);
    static_assert(GLES3 == 2 && static_cast<API>(GfxAPI::GLES3) == GLES3);
    static_assert(METAL == 3 && static_cast<API>(GfxAPI::METAL) == METAL);
    static_assert(VULKAN == 4 && static_cast<API>(GfxAPI::VULKAN) == VULKAN);
    static_assert(NVN == 5 && static_cast<API>(GfxAPI::NVN) == NVN);
    static_assert(WEBGPU == 8 && static_cast<API>(GfxAPI::WEBGPU) == WEBGPU);
    return static_cast<API>(cc::gfx::Device::getInstance()->getGfxAPI());
}

DeviceGFX::DeviceGFX()
    : _lightLimits{
          Configuration::getInstance()->getValue("cocos.3d.max_dir_light_in_shader").asInt(),
          Configuration::getInstance()->getValue("cocos.3d.max_point_light_in_shader").asInt(),
          Configuration::getInstance()->getValue("cocos.3d.max_spot_light_in_shader").asInt()}
{
    const auto* device = gfx::Device::getInstance();
    if (!device)
    {
        ccMessageBox("Please call createDevice()", "Error");
        CC_ASSERT(false);
        return;
    }
    _deviceInfo = new DeviceInfoGFX();
    if (!_deviceInfo || _deviceInfo->init() == false)
    {
        delete _deviceInfo;
        _deviceInfo = nullptr;
    }
    else if (device->getGfxAPI() != gfx::API::UNKNOWN)
    {
        const auto* agent = gfx::DeviceAgent::getInstance();
        publishGraphicsInfo(*_deviceInfo, static_cast<int>(device->getGfxAPI()), agent && agent->isMultithreaded());
    }
    cc::gfx::setPipelineCacheFolderHandler([]() {
        return FileUtils::getInstance()->getWritablePath();
    });
}

static void clearBuiltinShaderInfo();

DeviceGFX::~DeviceGFX()
{
    ProgramCache::destroyInstance();
    clearBuiltinShaderInfo();
    delete _deviceInfo;
    _deviceInfo = nullptr;
}

CommandBuffer* DeviceGFX::newCommandBuffer()
{
    return cc::IntrusivePtr{new CommandBufferGFX()}.detach();
}

Buffer* DeviceGFX::newBuffer(std::size_t size, BufferType type, BufferUsage usage)
{
    return cc::IntrusivePtr{new BufferGFX(size, type, usage)}.detach();
}

Buffer* DeviceGFX::newBuffer(size_t size, size_t stride, BufferType type, BufferUsage usage)
{
    cc::gfx::BufferInfo info;
    switch (type)
    {
    case BufferType::VERTEX:
        info.usage = cc::gfx::BufferUsageBit::VERTEX;
        break;
    case BufferType::INDEX:
        info.usage = cc::gfx::BufferUsageBit::INDEX;
        break;
    default:;
    }
    info.memUsage = UtilsGFX::toMemoryUsage(usage);
    info.size     = (uint32_t)size;
    info.stride   = (uint32_t)stride;
    //info.flags    = cc::gfx::BufferFlags::ENABLE_STAGING_WRITE;
    return cc::IntrusivePtr{new BufferGFX(info)}.detach();
}

TextureBackend* DeviceGFX::newTexture(const TextureDescriptor& descriptor)
{
    switch (descriptor.textureType)
    {
    case TextureType::TEXTURE_2D:
        return cc::IntrusivePtr{new Texture2DGFX(descriptor)}.detach();
    case TextureType::TEXTURE_CUBE:
        return cc::IntrusivePtr{new TextureCubeGFX(descriptor)}.detach();
    default:
        return nullptr;
    }
}

RenderTarget* DeviceGFX::newDefaultRenderTarget(TargetBufferFlags rtf)
{
    cc::IntrusivePtr rt{new RenderTargetGFX(true)};
    rt->setTargetFlags(rtf);
    return rt.detach();
}

RenderTarget* DeviceGFX::newRenderTarget(
    TargetBufferFlags rtf,
    TextureBackend* colorAttachment,
    TextureBackend* depthAttachment,
    TextureBackend* stencilAttachhment)
{
    cc::IntrusivePtr rt{new RenderTargetGFX(false)};
    rt->setTargetFlags(rtf);
    RenderTarget::ColorAttachment colors{{colorAttachment, 0}};
    rt->setColorAttachment(colors);
    rt->setDepthAttachment(depthAttachment);
    rt->setStencilAttachment(stencilAttachhment);
    return rt.detach();
}

ShaderModule* DeviceGFX::newShaderModule(backend::ShaderStage stage, std::string_view source)
{
    return cc::IntrusivePtr{new ShaderModuleGFX(stage, source)}.detach();
}

DepthStencilState* DeviceGFX::newDepthStencilState()
{
    return cc::IntrusivePtr{new DepthStencilStateGFX()}.detach();
}

RenderPipeline* DeviceGFX::newRenderPipeline()
{
    return cc::IntrusivePtr{new RenderPipelineGFX()}.detach();
}

Program* DeviceGFX::newProgram(const ShaderInfo& info)
{
    cc::gfx::ShaderInfo inf;
    inf.name = info.name;
    for (const auto& s : info.stages)
    {
        cc::gfx::ShaderStage stage;
        stage.stage  = (decltype(stage.stage))s.stage;
        stage.source = s.source;
        inf.stages.push_back(stage);
    }
    for (const auto& a : info.attributes)
    {
        cc::gfx::Attribute attribute;
        attribute.name         = a.name;
        attribute.format       = UtilsGFX::toAttributeType(a.format);
        attribute.isNormalized = a.isNormalized;
        attribute.stream       = a.stream;
        attribute.isInstanced  = a.isInstanced;
        attribute.location     = a.location;
        inf.attributes.push_back(attribute);
    }
    for (const auto& b : info.blocks)
    {
        cc::gfx::UniformBlock block;
        block.set     = b.set;
        block.binding = b.binding;
        block.name    = b.name;
        block.count   = b.count;
        for (const auto& u : b.members)
        {
            cc::gfx::Uniform uniform;
            uniform.name  = u.name;
            uniform.type  = (decltype(uniform.type))u.type;
            uniform.count = u.count;
            block.members.push_back(uniform);
        }
        inf.blocks.push_back(block);
    }
    for (const auto& b : info.buffers)
    {
        cc::gfx::UniformStorageBuffer buffer;
        buffer.set          = b.set;
        buffer.binding      = b.binding;
        buffer.name         = b.name;
        buffer.count        = b.count;
        buffer.memoryAccess = (decltype(buffer.memoryAccess))b.memoryAccess;
        inf.buffers.push_back(buffer);
    }
    for (const auto& s : info.samplerTextures)
    {
        cc::gfx::UniformSamplerTexture st;
        st.set     = s.set;
        st.binding = s.binding;
        st.name    = s.name;
        st.type    = (decltype(st.type))s.type;
        st.count   = s.count;
        inf.samplerTextures.push_back(st);
    }
    cc::IntrusivePtr p{new ProgramGFX(inf)};
    if (p && !p->isValid())
    {
        return nullptr;
    }
    return p.detach();
}

static std::unordered_map<std::size_t, cc::gfx::AttributeList> BuiltinShaderAttributes;
static std::unordered_map<std::size_t, cc::gfx::UniformList> BuiltinShaderUniforms;
static std::unordered_map<std::size_t, cc::gfx::UniformList> BuiltinShaderLightCommonUniforms;
static std::unordered_map<std::size_t, cc::gfx::UniformSamplerTextureList> BuiltinShaderTextures;
static std::unordered_map<std::size_t, std::string> BuiltinShaderNames;

Program* DeviceGFX::newProgram(std::string_view vertexShader, std::string_view fragmentShader)
{
    initBuiltinShaderInfo();
    cc::gfx::ShaderInfo info;
    cc::gfx::ShaderStage stage;
    stage.source = vertexShader;
    stage.stage  = cc::gfx::ShaderStageFlagBit::VERTEX;
    info.stages.emplace_back(stage);
    stage.source = fragmentShader;
    stage.stage  = cc::gfx::ShaderStageFlagBit::FRAGMENT;
    info.stages.emplace_back(stage);

    const auto vertKey = std::hash<std::string_view>{}(vertexShader);
    const auto fragKey = std::hash<std::string_view>{}(fragmentShader);

    const auto it1 = BuiltinShaderAttributes.find(vertKey);
    if (it1 != BuiltinShaderAttributes.end())
        info.attributes = it1->second;
    auto it2 = BuiltinShaderUniforms.find(vertKey);
    if (it2 != BuiltinShaderUniforms.end() && !it2->second.empty())
    {
        cc::gfx::UniformBlock block;
        block.name    = "VSBlock";
        block.members = it2->second;
        block.binding = 0;
        block.count   = 1;
        info.blocks.emplace_back(block);
    }
    it2 = BuiltinShaderUniforms.find(fragKey);
    if (it2 != BuiltinShaderUniforms.end() && !it2->second.empty())
    {
        cc::gfx::UniformBlock block;
        block.name    = "FSBlock";
        block.members = it2->second;
        block.binding = 1;
        block.count   = 1;
        info.blocks.emplace_back(block);
    }
    it2 = BuiltinShaderLightCommonUniforms.find(fragKey);
    if (it2 != BuiltinShaderLightCommonUniforms.end() && !it2->second.empty())
    {
        cc::gfx::UniformBlock block;
        block.name    = "CommonLightBlock";
        block.members = it2->second;
        block.binding = 2;
        block.count   = 1;
        info.blocks.emplace_back(block);
    }
    const auto it3 = BuiltinShaderTextures.find(fragKey);
    if (it3 != BuiltinShaderTextures.end())
        info.samplerTextures = it3->second;
    if (info.blocks.size() > 1)
    {
        info.name = "[Builtin]";
        if (BuiltinShaderNames.count(vertKey))
            info.name += " " + BuiltinShaderNames.at(vertKey);
        if (BuiltinShaderNames.count(fragKey))
            info.name += " " + BuiltinShaderNames.at(fragKey);
    }
    cc::IntrusivePtr ret{new ProgramGFX(info)};
    if (!ret->isValid())
    {
        return nullptr;
    }
    return ret.detach();
}

struct BuiltinShaderHelper
{
    cc::gfx::AttributeList* alist             = nullptr;
    cc::gfx::UniformList* ulist               = nullptr;
    cc::gfx::UniformSamplerTextureList* tlist = nullptr;
    std::size_t key                           = 0;
    BuiltinShaderHelper& set(const std::string& str)
    {
        key   = std::hash<std::string>{}(str);
        alist = &(BuiltinShaderAttributes[key] = {});
        ulist = &(BuiltinShaderUniforms[key] = {});
        tlist = &(BuiltinShaderTextures[key] = {});
        return *this;
    }
    BuiltinShaderHelper& attr(
        const std::string& name, VertexFormat format, bool isNormalized = false, int32_t location = -1)
    {
        cc::gfx::Attribute attr;
        attr.name         = name;
        attr.format       = UtilsGFX::toAttributeType(format);
        attr.isNormalized = isNormalized;
        if (location < 0)
            location = alist->size();
        attr.location = location;
        alist->emplace_back(attr);
        return *this;
    }
    BuiltinShaderHelper& uniform(const std::string& name, cc::gfx::Type type, uint32_t count = 1)
    {
        cc::gfx::Uniform uniform;
        uniform.name  = name;
        uniform.type  = type;
        uniform.count = count;
        ulist->emplace_back(uniform);
        return *this;
    }
    BuiltinShaderHelper& texture(
        const std::string& name = "u_texture", cc::gfx::Type type = cc::gfx::Type::SAMPLER2D, uint32_t binding = 2)
    {
        cc::gfx::UniformSamplerTexture uniform;
        uniform.name    = name;
        uniform.type    = type;
        uniform.count   = 1;
        uniform.binding = binding;
        tlist->emplace_back(uniform);
        return *this;
    }
    BuiltinShaderHelper& name(const std::string& name)
    {
        BuiltinShaderNames[key] = name;
        return *this;
    }
};

static void clearBuiltinShaderInfo()
{
    BuiltinShaderAttributes.clear();
    BuiltinShaderUniforms.clear();
    BuiltinShaderLightCommonUniforms.clear();
    BuiltinShaderTextures.clear();
    BuiltinShaderNames.clear();
}

std::string DeviceGFX::LightLimits::shaderMacros() const
{
    constexpr auto def = "\n#define MAX_DIRECTIONAL_LIGHT_NUM %d \n"
        "\n#define MAX_POINT_LIGHT_NUM %d \n"
        "\n#define MAX_SPOT_LIGHT_NUM %d \n"
        "#define POINT_LIGHT_LOCATION %d\n"
        "#define SPOT_LIGHT_LOCATION %d\n"
        "#define SPOT_DIRECTION_LOCATION %d\n";
    // GLSL ES requires literal locations. Slot 1 also carries the non-mapped normal.
    const int firstPoint = 1 + (directional > 0 ? directional : 1);
    return StringUtils::format(def, directional, point, spot,
        firstPoint, firstPoint + point, firstPoint + point + spot);
}

void DeviceGFX::initBuiltinShaderInfo()
{
    if (!BuiltinShaderAttributes.empty())
        return;
    using cc::gfx::Type;
    auto helper = BuiltinShaderHelper();
    // attributes here only indicates shader info
    helper.set(positionColor_vert)
        .name("positionColor_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_color", VertexFormat::FLOAT4)
        .uniform("u_MVPMatrix", Type::MAT4);
    // helper.set(positionColor_frag).name("positionColor_frag");
    helper.set(positionTexture_vert)
        .name("positionTexture_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(positionTexture_frag).name("positionTexture_frag").texture();
    helper.set(positionTextureColor_vert)
        .name("positionTextureColor_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_color", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(positionTextureColor_frag).name("positionTextureColor_frag").texture();
#if defined(__ANDROID__) && CC_VIDEO_NATIVE_OUTPUT
    helper.set(video::ahb::alphaFragment)
        .name("video_ahb_alpha_frag")
        .texture("u_texture", Type::SAMPLER2D, 2)
        .texture("u_mask", Type::SAMPLER2D, 3);
#endif
#if CC_VIDEO_DMABUF
    // A built-in sprite vertex shader supplies VSBlock. Register both stages
    // so that the explicit block list also includes the video color matrix.
    helper.set(video::vt::fragment)
        .name("video420_frag")
        .uniform("u_range", Type::FLOAT4)
        .uniform("u_coeff", Type::FLOAT4)
        .texture()
        .texture("u_texture1", Type::SAMPLER2D, 3);
    helper.set(video::vt::alphaFragment())
        .name("video420_alpha_frag")
        .uniform("u_range", Type::FLOAT4)
        .uniform("u_coeff", Type::FLOAT4)
        .texture()
        .texture("u_texture1", Type::SAMPLER2D, 3)
        .texture("u_mask", Type::SAMPLER2D, 4);
#endif
    helper.set(positionTextureColorAlphaTest_frag)
        .name("positionTextureColorAlphaTest_frag")
        .uniform("u_alpha_value", Type::FLOAT)
        .texture();
    helper.set(fontGlyph_frag).name("fontGlyph_frag").uniform("u_textColor", Type::FLOAT4).uniform("u_glyphParams", Type::FLOAT4).texture();
    helper.set(label_normal_frag).name("label_normal_frag").uniform("u_textColor", Type::FLOAT4).texture();
    helper.set(label_distanceNormal_frag)
        .name("label_distanceNormal_frag")
        .uniform("u_textColor", Type::FLOAT4)
        .texture();
    helper.set(labelOutline_frag)
        .name("labelOutline_frag")
        .uniform("u_effectColor", Type::FLOAT4)
        .uniform("u_textColor", Type::FLOAT4)
        .uniform("u_effectType", Type::INT)
        .texture();
    helper.set(labelDistanceFieldGlow_frag)
        .name("labelDistanceFieldGlow_frag")
        .uniform("u_effectColor", Type::FLOAT4)
        .uniform("u_textColor", Type::FLOAT4)
        .texture();
    // helper.set(lineColor3D_frag).name("lineColor3D_frag");
    helper.set(lineColor3D_vert)
        .name("lineColor3D_vert")
        .attr("a_position", VertexFormat::FLOAT3)
        .attr("a_color", VertexFormat::FLOAT4)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(positionColorLengthTexture_vert)
        .name("positionColorLengthTexture_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .attr("a_color", VertexFormat::FLOAT4)
        .uniform("u_alpha", Type::FLOAT)
        .uniform("u_MVPMatrix", Type::MAT4);
    // helper.set(positionColorLengthTexture_frag).name("positionColorLengthTexture_frag");
    helper.set(positionColorTextureAsPointsize_vert)
        .name("positionColorTextureAsPointsize_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_color", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .uniform("u_alpha", Type::FLOAT)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(position_vert)
        .name("position_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(layer_radialGradient_frag)
        .name("layer_radialGradient_frag")
        .uniform("u_startColor", Type::FLOAT4)
        .uniform("u_endColor", Type::FLOAT4)
        .uniform("u_center", Type::FLOAT2)
        .uniform("u_radius", Type::FLOAT)
        .uniform("u_expand", Type::FLOAT);
    helper.set(grayScale_frag).name("grayScale_frag").texture();
    helper.set(CC2D_quadTexture_vert)
        .name("CC2D_quadTexture_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_color", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(CC2D_quadColor_vert)
        .name("CC2D_quadColor_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_color", VertexFormat::FLOAT4)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(CC2D_quadTexture_frag).name("CC2D_quadTexture_frag").uniform("u_color", Type::FLOAT4).texture();
    helper.set(CC2D_quadColor_frag).name("CC2D_quadColor_frag").uniform("u_color", Type::FLOAT4);
    helper.set(positionUColor_vert)
        .name("positionUColor_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .uniform("u_color", Type::FLOAT4)
        .uniform("u_MVPMatrix", Type::MAT4);
    // helper.set(positionUColor_frag).name("positionUColor_frag");
#if defined(__APPLE__) && defined(CC_USE_METAL) && CC_ENABLE_VIDEO_TEXTURE
    helper.set(video::vt::fragment)
        .name("vt_biplanar")
        .uniform("u_range", Type::FLOAT4)
        .uniform("u_coeff", Type::FLOAT4)
        .texture("u_texture", Type::SAMPLER2D, 2)
        .texture("u_texture1", Type::SAMPLER2D, 3);
#endif
    helper.set(dualSampler_frag)
        .name("dualSampler_frag")
        .texture("u_texture", Type::SAMPLER2D, 2)
        .texture("u_texture1", Type::SAMPLER2D, 3);
    helper.set(dualSampler_gray_frag)
        .name("dualSampler_gray_frag")
        .texture("u_texture", Type::SAMPLER2D, 2)
        .texture("u_texture1", Type::SAMPLER2D, 3);
    helper.set(dualSampler_hsv_frag)
        .name("dualSampler_hsv_frag")
        .texture("u_texture", Type::SAMPLER2D, 2)
        .texture("u_texture1", Type::SAMPLER2D, 3)
        .uniform("u_mix_hsv", Type::MAT3)
        .uniform("u_filter_rgb", Type::FLOAT3);
    helper.set(hsv_frag)
        .name("hsv_frag")
        .texture("u_texture", Type::SAMPLER2D, 2)
        .uniform("u_mix_hsv", Type::MAT3)
        .uniform("u_filter_rgb", Type::FLOAT3);
    helper.set(cameraClear_vert)
        .name("cameraClear_vert")
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_color", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .uniform("depth", Type::FLOAT);
    // helper.set(cameraClear_frag).name("cameraClear_frag");
    helper.set(CC3D_color_frag).name("CC3D_color_frag").uniform("u_color", Type::FLOAT4);

    std::string def                = _lightLimits.shaderMacros();
    std::string normalMapDef       = "\n#define USE_NORMAL_MAPPING 1 \n";
    const auto& [nDir, nPoint, nSpot] = _lightLimits;
    const int SKINNING_JOINT_COUNT = 60;

    helper.set(def + CC3D_colorNormal_frag);
    if (nDir > 0)
        helper.uniform("u_DirLightSourceColor", Type::FLOAT3, nDir);
    //.uniform("u_DirLightSourceDirection", Type::FLOAT3, nDir);
    if (nPoint > 0)
        helper.uniform("u_PointLightSourceColor", Type::FLOAT3, nPoint)
            .uniform("u_PointLightSourceRangeInverse", Type::FLOAT, nPoint);
    if (nSpot > 0)
        helper
            .uniform("u_SpotLightSourceColor", Type::FLOAT3, nSpot)
            //.uniform("u_SpotLightSourceDirection", Type::FLOAT3, nSpot)
            .uniform("u_SpotLightSourceInnerAngleCos", Type::FLOAT, nSpot)
            .uniform("u_SpotLightSourceOuterAngleCos", Type::FLOAT, nSpot)
            .uniform("u_SpotLightSourceRangeInverse", Type::FLOAT, nSpot);
    helper.uniform("u_AmbientLightSourceColor", Type::FLOAT3).uniform("u_color", Type::FLOAT4);

    helper.set(def + CC3D_colorNormalTexture_frag);
    if (nDir > 0)
        helper.uniform("u_DirLightSourceColor", Type::FLOAT3, nDir);
    //.uniform("u_DirLightSourceDirection", Type::FLOAT3, nDir);
    if (nPoint > 0)
        helper.uniform("u_PointLightSourceColor", Type::FLOAT3, nPoint)
            .uniform("u_PointLightSourceRangeInverse", Type::FLOAT, nPoint);
    if (nSpot > 0)
        helper
            .uniform("u_SpotLightSourceColor", Type::FLOAT3, nSpot)
            //.uniform("u_SpotLightSourceDirection", Type::FLOAT3, nSpot)
            .uniform("u_SpotLightSourceInnerAngleCos", Type::FLOAT, nSpot)
            .uniform("u_SpotLightSourceOuterAngleCos", Type::FLOAT, nSpot)
            .uniform("u_SpotLightSourceRangeInverse", Type::FLOAT, nSpot);
    helper.uniform("u_AmbientLightSourceColor", Type::FLOAT3)
        .uniform("u_color", Type::FLOAT4)
        .texture("u_texture", Type::SAMPLER2D, 3);

    helper.set(def + normalMapDef + CC3D_colorNormalTexture_frag);
    if (nDir > 0)
        helper.uniform("u_DirLightSourceColor", Type::FLOAT3, nDir);
    //.uniform("u_DirLightSourceDirection", Type::FLOAT3, nDir);
    if (nPoint > 0)
        helper.uniform("u_PointLightSourceColor", Type::FLOAT3, nPoint)
            .uniform("u_PointLightSourceRangeInverse", Type::FLOAT, nPoint);
    if (nSpot > 0)
        helper
            .uniform("u_SpotLightSourceColor", Type::FLOAT3, nSpot)
            //.uniform("u_SpotLightSourceDirection", Type::FLOAT3, nSpot)
            .uniform("u_SpotLightSourceInnerAngleCos", Type::FLOAT, nSpot)
            .uniform("u_SpotLightSourceOuterAngleCos", Type::FLOAT, nSpot)
            .uniform("u_SpotLightSourceRangeInverse", Type::FLOAT, nSpot);
    helper.uniform("u_AmbientLightSourceColor", Type::FLOAT3)
        .uniform("u_color", Type::FLOAT4)
        .texture("u_normalTex", Type::SAMPLER2D, 4)
        .texture("u_texture", Type::SAMPLER2D, 3);

    helper.set(CC3D_colorTexture_frag).uniform("u_color", Type::FLOAT4).texture();

    helper.set(CC3D_particleTexture_frag).uniform("u_color", Type::FLOAT4).texture();

    helper.set(CC3D_particleColor_frag).uniform("u_color", Type::FLOAT4);

    helper.set(CC3D_particle_vert)
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_color", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .uniform("u_PMatrix", Type::MAT4);

    helper.set(def + CC3D_positionNormalTexture_vert);
    helper.attr("a_position", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .attr("a_normal", VertexFormat::FLOAT3)
        .uniform("u_MVPMatrix", Type::MAT4)
        .uniform("u_MVMatrix", Type::MAT4)
        .uniform("u_PMatrix", Type::MAT4)
        .uniform("u_NormalMatrix", Type::MAT3);

    helper.set(def + normalMapDef + CC3D_positionNormalTexture_vert);
    helper.attr("a_position", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .attr("a_normal", VertexFormat::FLOAT3)
        .attr("a_tangent", VertexFormat::FLOAT3)
        .attr("a_binormal", VertexFormat::FLOAT3)
        .uniform("u_MVPMatrix", Type::MAT4)
        .uniform("u_MVMatrix", Type::MAT4)
        .uniform("u_PMatrix", Type::MAT4)
        .uniform("u_NormalMatrix", Type::MAT3);

    helper.set(def + CC3D_skinPositionNormalTexture_vert);
    helper.attr("a_position", VertexFormat::FLOAT3)
        .attr("a_blendWeight", VertexFormat::FLOAT4)
        .attr("a_blendIndex", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .attr("a_normal", VertexFormat::FLOAT3)
        .uniform("u_matrixPalette", Type::FLOAT4, SKINNING_JOINT_COUNT * 3)
        .uniform("u_MVMatrix", Type::MAT4)
        .uniform("u_PMatrix", Type::MAT4)
        .uniform("u_NormalMatrix", Type::MAT3);

    helper.set(def + normalMapDef + CC3D_skinPositionNormalTexture_vert);
    helper.attr("a_position", VertexFormat::FLOAT3)
        .attr("a_blendWeight", VertexFormat::FLOAT4)
        .attr("a_blendIndex", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .attr("a_normal", VertexFormat::FLOAT3)
        .attr("a_tangent", VertexFormat::FLOAT3)
        .attr("a_binormal", VertexFormat::FLOAT3)
        .uniform("u_matrixPalette", Type::FLOAT4, SKINNING_JOINT_COUNT * 3)
        .uniform("u_MVMatrix", Type::MAT4)
        .uniform("u_PMatrix", Type::MAT4)
        .uniform("u_NormalMatrix", Type::MAT3);

    helper.set(CC3D_positionTexture_vert)
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(CC3D_skinPositionTexture_vert)
        .attr("a_position", VertexFormat::FLOAT3)
        .attr("a_blendWeight", VertexFormat::FLOAT4)
        .attr("a_blendIndex", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .uniform("u_matrixPalette", Type::FLOAT4, SKINNING_JOINT_COUNT * 3)
        .uniform("u_MVPMatrix", Type::MAT4);
    helper.set(CC3D_skybox_frag).texture("u_Env", Type::SAMPLER_CUBE, 2).uniform("u_color", Type::FLOAT4);
    helper.set(CC3D_skybox_vert).attr("a_position", VertexFormat::FLOAT3).uniform("u_cameraRot", Type::MAT4);
    helper.set(CC3D_terrain_frag)
        .uniform("u_color", Type::FLOAT3)
        .uniform("u_has_alpha", Type::INT)
        .uniform("u_has_light_map", Type::INT)
        .uniform("u_detailSize", Type::FLOAT, 4)
        .uniform("u_lightDir", Type::FLOAT3)
        .texture("u_alphaMap", Type::SAMPLER2D, 2)
        .texture("u_texture0", Type::SAMPLER2D, 3)
        .texture("u_texture1", Type::SAMPLER2D, 4)
        .texture("u_texture2", Type::SAMPLER2D, 5)
        .texture("u_texture3", Type::SAMPLER2D, 6)
        .texture("u_lightMap", Type::SAMPLER2D, 7);
    helper.set(CC3D_terrain_vert)
        .attr("a_position", VertexFormat::FLOAT4)
        .attr("a_texCoord", VertexFormat::FLOAT2)
        .attr("a_normal", VertexFormat::FLOAT3)
        .uniform("u_MVPMatrix", Type::MAT4);

    const std::string CommonLightBlock = ".CommonLightBlock";
    const auto CommonLightBlockKey     = std::hash<std::string>{}(CommonLightBlock);
    helper.set(CommonLightBlock);
    if (nDir > 0)
        helper.uniform("u_DirLightSourceDirection", Type::FLOAT3, nDir);
    if (nPoint > 0)
        helper.uniform("u_PointLightSourcePosition", Type::FLOAT3, nPoint);
    if (nSpot > 0)
        helper.uniform("u_SpotLightSourcePosition", Type::FLOAT3, nSpot)
            .uniform("u_SpotLightSourceDirection", Type::FLOAT3, nSpot);

    BuiltinShaderLightCommonUniforms[std::hash<std::string>{}(def + CC3D_colorNormal_frag)] =
        BuiltinShaderUniforms[CommonLightBlockKey];
    BuiltinShaderLightCommonUniforms[std::hash<std::string>{}(def + CC3D_colorNormalTexture_frag)] =
        BuiltinShaderUniforms[CommonLightBlockKey];
    BuiltinShaderLightCommonUniforms[std::hash<std::string>{}(def + normalMapDef + CC3D_colorNormalTexture_frag)] =
        BuiltinShaderUniforms[CommonLightBlockKey];
}

CC_BACKEND_END
