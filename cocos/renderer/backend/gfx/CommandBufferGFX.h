#pragma once
#include "renderer/backend/Macros.h"
#include "renderer/Capture.h"
#include "renderer/backend/CommandBuffer.h"
#include "renderer/backend/VertexLayout.h"
#include "renderer/backend/gfx/BufferGFX.h"
#include "renderer/backend/gfx/RenderTargetGFX.h"
#include "base/EventListenerCustom.h"
#include "gfx/backend/GFXDeviceManager.h"
#include "base/RefMap.h"
#include "math/Math.h"
#include <span>
#include <vector>

CC_BACKEND_BEGIN

class ProgramStateGFX;
class Texture2DGFX;
class BufferGFX;
class RenderPipelineGFX;
class ProgramGFX;
class DepthStencilStateGFX;

class CommandBufferGFX final : public CommandBuffer
{
public:
    CommandBufferGFX();
    ~CommandBufferGFX() override;

    bool beginFrame() override;
    void shutdownSurface();
    bool detachSurface();
    bool attachSurface(void* windowHandle, uint32_t width, uint32_t height);
    bool resizeSurface(uint32_t width, uint32_t height);
    bool hasSurfaceFailed() const;
    bool hasDeviceLost() const;
    uint64_t getPresentCount() const;
    bool isFrameActive() const { return _frameStarted && !hasDeviceLost(); }

    bool canUploadTexture(TextureBackend* texture, uint32_t x, uint32_t y, uint32_t width,
                          uint32_t height, size_t byteCount);
    struct TextureCopyRegion
    {
        uint32_t x, y, width, height;
        const uint8_t* pixels;
    };
    bool encodeTextureUploads(TextureBackend* texture, std::span<const TextureCopyRegion> regions);
    void keepAliveForSubmission(std::shared_ptr<void> lifetime);
    void collectGpuCompletions(bool poll = false, bool wait = false);

    void beginRenderPass(const RenderTarget* renderTarget, const RenderPassDescriptor& descriptor) override;

    void setRenderPipeline(RenderPipeline* renderPipeline) override;

    void setViewport(int x, int y, unsigned int w, unsigned int h) override;

    void setCullMode(CullMode mode) override;

    void setWinding(Winding winding) override;

    void setVertexBuffer(Buffer* buffer) override;

    void setProgramState(ProgramState* programState) override;

    void setIndexBuffer(Buffer* buffer) override;

    void drawArrays(PrimitiveType primitiveType, std::size_t start, std::size_t count, bool wireframe = false) override;

    void drawElements(
        PrimitiveType primitiveType,
        IndexFormat indexType,
        std::size_t count,
        std::size_t offset,
        bool wireframe = false) override;

    void endRenderPass() override;

    void endFrame() override;

    void setLineWidth(float lineWidth) override;

    void setScissorRect(bool isEnabled, float x, float y, float width, float height) override;

    void setDepthStencilState(DepthStencilState* depthStencilState) override;

    void updateDepthStencilState(const DepthStencilDescriptor& descriptor) override;

    void updatePipelineState(const RenderTarget* rt, const PipelineDescriptor& descriptor) override;

    void readPixels(RenderTarget* rt, std::function<void(const PixelBufferDescriptor&)> callback) override;

#ifdef CC_USE_VULKAN
    void captureScreenToFile(std::shared_ptr<cc::detail::ScreenFile> file);
    void drainScreenCaptures();
#endif

private:
    struct Viewport
    {
        int x          = 0;
        int y          = 0;
        unsigned int w = 0;
        unsigned int h = 0;
    };

    void prepareDrawing(bool useIndex, const cc::gfx::DrawInfo& drawInfo, IndexFormat indexType = IndexFormat::U_SHORT);
    struct LayoutHash
    {
        size_t operator()(const VertexLayout& layout) const;
    };
    const cc::gfx::AttributeList& getAttributesFromProgramState(ProgramState* state);
    static cc::gfx::AttributeList generateAttributeList(const VertexLayout& layout);
    void setUniforms(ProgramGFX* program);
    void cleanResources();
    void resetDefaultFBO();

    struct SubmissionResources
    {
        gfx::GpuCompletion completed;
        std::vector<std::shared_ptr<void>> lifetimes;
        std::vector<cc::IntrusivePtr<TextureBackend>> textures;
    };
    SubmissionResources _recordedResources;
    std::vector<SubmissionResources> _inFlightResources;

    std::vector<cc::gfx::Swapchain*> swapchains;
#ifdef CC_USE_VULKAN
    std::shared_ptr<cc::detail::ScreenFile> _screenCapture;
#endif

    cc::gfx::CommandBuffer* _cb = nullptr;
    cc::IntrusivePtr<RenderTargetGFX> _defaultRT;
    uint32_t _defaultRTGeneration = 0;
    cc::IntrusivePtr<cc::gfx::Framebuffer> _currentFBO;
    cc::gfx::Extent _currentFBOSize;
    cc::RefVector<cc::gfx::Framebuffer*> _usedFBOs;

    cc::gfx::RenderPass* _currentPass = nullptr;
    cc::RefMap<uint32_t, cc::gfx::PipelineState*> _pstates;
    std::vector<cc::gfx::PipelineLayout*> _pLayout;
    cc::gfx::PipelineStateInfo _pstateinfo;
    XXH32_state_s* _pstateInfoHash = nullptr;

    struct CachedInputAssembler
    {
        // InputAssembler borrows its buffers. Release it before the buffers.
        cc::IntrusivePtr<gfx::Buffer> vertex;
        cc::IntrusivePtr<gfx::Buffer> index;
        cc::IntrusivePtr<gfx::InputAssembler> assembler;
        IndexFormat indexType;
        bool used;
    };
    std::unordered_multimap<uint32_t, CachedInputAssembler> _inputAssemblers;

    cc::IntrusivePtr<BufferGFX> _vertexBuffer;
    cc::IntrusivePtr<BufferGFX> _indexBuffer;
    ProgramState* _programState = nullptr;
    std::unordered_map<ProgramState*, cc::IntrusivePtr<ProgramState>> _usedProgramStates;
    RenderPipelineGFX* _renderPipeline          = nullptr;
    DepthStencilStateGFX* _depthStencilStateGFX = nullptr;
    std::unordered_map<VertexLayout, cc::gfx::AttributeList, LayoutHash> _attributeLists;
    cc::Vector<TextureBackend*> _tmpTextures;

    float _lineWidth     = 1.f;
    CullMode _cullMode   = CullMode::NONE;
    bool _scissorEnabled = false;
    cc::gfx::Rect _scissorRect;
    cc::gfx::Viewport _viewPort;

    bool _screenResized = false;
    bool _skipCurrentRenderPass = false;
    bool _frameStarted = false;
    bool _surfaceClosed = false;
    bool _surfaceFailed = false;
    bool _surfaceDetached = false;
    bool _deviceLost = false;
    EventListenerCustom* _windowResizedListener = nullptr;

#if CC_ENABLE_CACHE_TEXTURE_DATA
    EventListenerCustom* _backToForegroundListener = nullptr;
#endif
};

CC_BACKEND_END
