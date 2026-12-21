/****************************************************************************
 Copyright (c) 2013-2016 Chukong Technologies Inc.
 Copyright (c) 2017-2018 Xiamen Yaji Software Co., Ltd.
 Copyright (c) 2020 C4games Ltd.
 Copyright (c) 2022 Bytedance Inc.

 https://axmolengine.github.io/

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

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
#include "renderer/Renderer.h"

#include <algorithm>

#include "renderer/TrianglesCommand.h"
#include "renderer/CustomCommand.h"
#include "renderer/CallbackCommand.h"
#include "renderer/GroupCommand.h"
#include "renderer/MeshCommand.h"
#include "renderer/Material.h"
#include "renderer/Technique.h"
#include "renderer/Pass.h"
#include "renderer/Texture2D.h"

#include "base/Configuration.h"
#include "base/Director.h"
#include "base/EventDispatcher.h"
#include "base/EventListenerCustom.h"
#include "base/EventType.h"
#include "2d/Camera.h"
#include "2d/Scene.h"
#include "xxhash.h"

#include "renderer/backend/Backend.h"
#include "renderer/backend/RenderTarget.h"
#include "gfx-base/GFXDef-common.h"
#include "renderer/backend/gfx/DeviceGFX.h"
#include "renderer/backend/gfx/ProgramGFX.h"
#include "renderer/backend/gfx/CommandBufferGFX.h"
#include "renderer/backend/gfx/UtilsGFX.h"
#include "backend/gfx/BufferGFX.h"

using DepthStencilFlags = cc::backend::DepthStencilFlags;
using TargetBufferFlags = cc::backend::TargetBufferFlags;

NS_CC_BEGIN

class TriangleBufferPool
{
public:
    struct TriangleBuffer
    {
        cc::IntrusivePtr<backend::BufferGFX> vb;
        cc::IntrusivePtr<backend::BufferGFX> ib;
        bool usedLastFrame = true;
    };
    struct VertexBuffer
    {
        std::vector<V3F_C4B_T2F> data;
        size_t used = 0;
    };
    struct IndexBuffer
    {
        std::vector<uint16_t> data;
        size_t used = 0;
    };

private:
    static constexpr size_t dataBlockSize = 16384;
    std::multimap<size_t, TriangleBuffer> buffers;
    std::multimap<size_t, TriangleBuffer> usedBuffers;
    std::multimap<size_t, VertexBuffer> vDatas;
    std::multimap<size_t, IndexBuffer> iDatas;
    size_t tbVTotal = 0;
    size_t tbITotal = 0;
    size_t tbVUsed  = 0;
    size_t tbIUsed  = 0;

    size_t vbTotal = 0;
    size_t vbUsed  = 0;
    size_t ibTotal = 0;
    size_t ibUsed  = 0;

public:
    TriangleBuffer nextBuffer(size_t vnum, size_t inum)
    {
        constexpr auto vstride = sizeof(V3F_C4B_T2F);
        constexpr auto istride = sizeof(uint16_t);
        const auto key = vnum + inum;
        for (auto it = buffers.lower_bound(key); it != buffers.end(); ++it)
        {
            const auto vs = it->second.vb->getSize();
            const auto is = it->second.ib->getSize();
            if (vs >= vnum * vstride && is >= inum * istride)
            {
                tbVUsed += vs;
                tbIUsed += is;
                it->second.usedLastFrame = true;
                return usedBuffers.insert(buffers.extract(it))->second;
            }
        }
        // Round large batches to blocks so a few more sprites can reuse this allocation.
        const auto capacity = [](size_t count) { return count <= 256 ? count : (count + 255) / 256 * 256; };
        const auto vCapacity = capacity(vnum);
        const auto iCapacity = capacity(inum);
        const auto vsize = vCapacity * vstride;
        const auto isize = iCapacity * istride;

        TriangleBuffer b;
        const auto device = backend::Device::getInstance();
        const auto d      = dynamic_cast<backend::DeviceGFX*>(device);
        CC_ASSERT(d);
        b.vb = static_cast<backend::BufferGFX*>(
            d->newBuffer(vsize, vstride, backend::BufferType::VERTEX, backend::BufferUsage::DYNAMIC));
        b.ib = static_cast<backend::BufferGFX*>(
            d->newBuffer(isize, istride, backend::BufferType::INDEX, backend::BufferUsage::DYNAMIC));
        CC_ASSERT(b.vb);
        CC_ASSERT(b.ib);
        b.vb->autorelease();
        b.ib->autorelease();
        usedBuffers.emplace(vCapacity + iCapacity, b);
        tbVTotal += vsize;
        tbITotal += isize;
        tbVUsed  += vsize;
        tbIUsed  += isize;
        return b;
    }
    V3F_C4B_T2F* nextVertexData(size_t vnum)
    {
        for (auto it = vDatas.lower_bound(vnum); it != vDatas.end(); ++it)
        {
            const auto used   = it->second.used;
            const auto unused = (ssize_t)it->second.data.size() - (ssize_t)used;
            if (unused >= vnum)
            {
                it->second.used += vnum;
                vbUsed          += vnum;
                return it->second.data.data() + used;
            }
        }
        const auto size = std::max(vnum, dataBlockSize);
        auto it         = vDatas.insert(std::pair(size, VertexBuffer{}));
        it->second.data.resize(size);
        it->second.used = vnum;
        vbTotal         += size;
        vbUsed          += vnum;
        return it->second.data.data();
    }
    uint16_t* nextIndexData(size_t inum)
    {
        for (auto it = iDatas.lower_bound(inum); it != iDatas.end(); ++it)
        {
            const auto used   = it->second.used;
            const auto unused = (ssize_t)it->second.data.size() - (ssize_t)used;
            if (unused >= inum)
            {
                it->second.used += inum;
                ibUsed         += inum;
                return it->second.data.data() + used;
            }
        }
        const auto size = std::max(inum, dataBlockSize);
        auto it         = iDatas.insert(std::pair(size, IndexBuffer{}));
        it->second.data.resize(size);
        it->second.used = inum;
        ibTotal         += size;
        ibUsed          += inum;
        return it->second.data.data();
    }
    void reuse()
    {
        // Keep one idle frame of buffers for alternating batch sizes.
        for (auto it = buffers.begin(); it != buffers.end();)
        {
            if (it->second.usedLastFrame)
            {
                it->second.usedLastFrame = false;
                ++it;
            }
            else
            {
                tbVTotal -= it->second.vb->getSize();
                tbITotal -= it->second.ib->getSize();
                it = buffers.erase(it);
            }
        }
        buffers.swap(usedBuffers);
        buffers.merge(usedBuffers); // add back the buffers still within their idle frame
        tbVUsed = 0;
        tbIUsed = 0;
        //
        {
            // remove unused
            for (auto it = vDatas.begin(); it != vDatas.end();)
            {
                if (it->second.used == 0)
                {
                    vbTotal -= it->second.data.size();
                    it = vDatas.erase(it);
                }
                else
                    ++it;
            }
        }
        for (auto& it : vDatas)
            it.second.used = 0;
        vbUsed = 0;
        //
        {
            // remove unused
            for (auto it = iDatas.begin(); it != iDatas.end();)
            {
                if (it->second.used == 0)
                {
                    ibTotal -= it->second.data.size();
                    it = iDatas.erase(it);
                }
                else
                    ++it;
            }
        }
        for (auto& it : iDatas)
            it.second.used = 0;
        ibUsed = 0;
    }
    void reset()
    {
        buffers.clear();
        usedBuffers.clear();
        vDatas.clear();
        iDatas.clear();
        tbVTotal = 0;
        tbITotal = 0;
        tbVUsed = 0;
        tbIUsed = 0;
        vbTotal = 0;
        vbUsed = 0;
        ibTotal = 0;
        ibUsed = 0;
    }
    size_t getMemorySize() const
    {
        size_t total = buffers.size() * sizeof(TriangleBuffer);
        for (auto&& it : buffers)
        {
            total += it.second.ib->getSize();
            total += it.second.vb->getSize();
        }
        for (auto&& it : vDatas)
            total += sizeof(it.first) + sizeof(it.second) + it.second.data.capacity() * sizeof(V3F_C4B_T2F);
        for (auto&& it : iDatas)
            total += sizeof(it.first) + sizeof(it.second) + it.second.data.capacity() * sizeof(uint16_t);
        return total;
    }
};
static TriangleBufferPool GlobalTriangleBufferPool;

// helper
static bool compareRenderCommand(RenderCommand* a, RenderCommand* b)
{
    return a->getGlobalOrder() < b->getGlobalOrder();
}

static bool compare3DCommand(RenderCommand* a, RenderCommand* b)
{
    return a->getDepth() > b->getDepth();
}

// queue
RenderQueue::RenderQueue()
{
}

void RenderQueue::emplace_back(RenderCommand* command)
{
    float z = command->getGlobalOrder();
    if (z < 0)
    {
        _commands[QUEUE_GROUP::GLOBALZ_NEG].emplace_back(command);
    }
    else if (z > 0)
    {
        _commands[QUEUE_GROUP::GLOBALZ_POS].emplace_back(command);
    }
    else
    {
        if (command->is3D())
        {
            if (command->isTransparent())
            {
                _commands[QUEUE_GROUP::TRANSPARENT_3D].emplace_back(command);
            }
            else
            {
                _commands[QUEUE_GROUP::OPAQUE_3D].emplace_back(command);
            }
        }
        else
        {
            _commands[QUEUE_GROUP::GLOBALZ_ZERO].emplace_back(command);
        }
    }
}

ssize_t RenderQueue::size() const
{
    ssize_t result(0);
    for (int index = 0; index < QUEUE_GROUP::QUEUE_COUNT; ++index)
    {
        result += _commands[index].size();
    }

    return result;
}

void RenderQueue::sort()
{
    // Don't sort _queue0, it already comes sorted
    std::stable_sort(std::begin(_commands[QUEUE_GROUP::TRANSPARENT_3D]),
                     std::end(_commands[QUEUE_GROUP::TRANSPARENT_3D]), compare3DCommand);
    std::stable_sort(std::begin(_commands[QUEUE_GROUP::GLOBALZ_NEG]), std::end(_commands[QUEUE_GROUP::GLOBALZ_NEG]),
                     compareRenderCommand);
    std::stable_sort(std::begin(_commands[QUEUE_GROUP::GLOBALZ_POS]), std::end(_commands[QUEUE_GROUP::GLOBALZ_POS]),
                     compareRenderCommand);
}

RenderCommand* RenderQueue::operator[](ssize_t index) const
{
    for (int queIndex = 0; queIndex < QUEUE_GROUP::QUEUE_COUNT; ++queIndex)
    {
        if (index < static_cast<ssize_t>(_commands[queIndex].size()))
            return _commands[queIndex][index];
        else
        {
            index -= _commands[queIndex].size();
        }
    }

    CCASSERT(false, "invalid index");
    return nullptr;
}

void RenderQueue::clear()
{
    for (int i = 0; i < QUEUE_GROUP::QUEUE_COUNT; ++i)
    {
        _commands[i].clear();
    }
}

void RenderQueue::realloc(size_t reserveSize)
{
    for (int i = 0; i < QUEUE_GROUP::QUEUE_COUNT; ++i)
    {
        _commands[i].clear();
        _commands[i].reserve(reserveSize);
    }
}

//
//
//
static const int DEFAULT_RENDER_QUEUE = 0;

//
// constructors, destructor, init
//
Renderer::Renderer()
{
    _groupCommandManager = cc::IntrusivePtr{new GroupCommandManager()}.detach();

    _commandGroupStack.push(DEFAULT_RENDER_QUEUE);

    _renderGroups.emplace_back();
    _queuedTriangleCommands.reserve(BATCH_TRIAGCOMMAND_RESERVED_SIZE);

    // for the batched TriangleCommand
    _triBatchesToDraw = new TriBatchToDraw[_triBatchesToDrawCapacity];
}

Renderer::~Renderer()
{
    clean();
    discardTextureUploads();
    _renderGroups.clear();

    for (auto&& clearCommand : _callbackCommandsPool)
        delete clearCommand;
    _callbackCommandsPool.clear();

    for (auto&& clearCommand : _groupCommandPool)
        delete clearCommand;
    _groupCommandPool.clear();

    _groupCommandManager->release();

    delete[] _triBatchesToDraw;
    GlobalTriangleBufferPool.reset();
    CC_SAFE_RELEASE(_depthStencilState);
    CC_SAFE_RELEASE(_commandBuffer);
    CC_SAFE_RELEASE(_renderPipeline);
    CC_SAFE_RELEASE(_defaultRT);
    CC_SAFE_RELEASE(_offscreenRT);
}

void Renderer::init()
{
    auto device    = backend::Device::getInstance();
    _commandBuffer = device->newCommandBuffer();
    // @MTL: the depth stencil flags must same render target and _dsDesc
    _dsDesc.flags = DepthStencilFlags::ALL;
    _defaultRT    = device->newDefaultRenderTarget(TargetBufferFlags::COLOR | TargetBufferFlags::DEPTH_AND_STENCIL);

    _currentRT      = _defaultRT;
    _renderPipeline = device->newRenderPipeline();
    _commandBuffer->setRenderPipeline(_renderPipeline);

    _depthStencilState = device->newDepthStencilState();
    _commandBuffer->setDepthStencilState(_depthStencilState);
}

backend::RenderTarget* Renderer::getOffscreenRenderTarget()
{
    if (_offscreenRT != nullptr)
        return _offscreenRT;
    return (_offscreenRT = backend::Device::getInstance()->newRenderTarget(TargetBufferFlags::COLOR |
                                                                           TargetBufferFlags::DEPTH_AND_STENCIL));
}

void Renderer::addCallbackCommand(std::function<void()> func, float globalZOrder)
{
    auto cmd = nextCallbackCommand();
    cmd->init(globalZOrder);
    cmd->func = std::move(func);
    addCommand(cmd);
}

void Renderer::addCommand(RenderCommand* command)
{
    int renderQueueID = _commandGroupStack.top();
    addCommand(command, renderQueueID);
}

void Renderer::addCommand(RenderCommand* command, int renderQueueID)
{
    CCASSERT(!_isRendering, "Cannot add command while rendering");
    CCASSERT(renderQueueID >= 0, "Invalid render queue");
    CCASSERT(command->getType() != RenderCommand::Type::UNKNOWN_COMMAND, "Invalid Command Type");

    _renderGroups[renderQueueID].emplace_back(command);
}

void Renderer::addOwnedCommand(RenderCommand* command, std::shared_ptr<void> lifetime)
{
    if (!command || !lifetime || _isRendering ||
        (command->getType() != RenderCommand::Type::CUSTOM_COMMAND &&
         command->getType() != RenderCommand::Type::TRIANGLES_COMMAND))
    {
        CCASSERT(false, "Invalid owned render command");
        return;
    }
    if (_ownedCommands.try_emplace(command, std::move(lifetime)).second)
        addCommand(command);
}

void Renderer::addOwnedCallbackCommand(std::function<void()> func, std::shared_ptr<void> lifetime, float globalZOrder)
{
    if (!lifetime || _isRendering)
    {
        CCASSERT(false, "Invalid owned callback");
        return;
    }
    // If either container runs out of memory, drop this command and release
    // its captures before the caller reports that the request was rejected.
    auto* cmd = nextCallbackCommand();
    try
    {
        cmd->init(globalZOrder);
        cmd->func = std::move(func);
        _ownedCommands.emplace(cmd, std::move(lifetime));
        addCommand(cmd);
    }
    catch (...)
    {
        _ownedCommands.erase(cmd);
        delete cmd;
        throw;
    }
}

bool Renderer::queueTextureUpload(backend::TextureBackend* texture, uint32_t x, uint32_t y, uint32_t width,
                                  uint32_t height, std::vector<uint8_t> pixels, std::shared_ptr<void> lifetime,
                                  std::function<void(bool)> onEncoded)
{
    auto* commands = static_cast<backend::CommandBufferGFX*>(_commandBuffer);
    if (_isRendering || !commands || !commands->canUploadTexture(texture, x, y, width, height, pixels.size()))
        return false;
    _textureUploads.push_back({cc::IntrusivePtr{texture}, x, y, width, height, std::move(pixels),
                               std::move(lifetime), std::move(onEncoded)});
    return true;
}

bool Renderer::isFrameActive() const
{
    return _commandBuffer && static_cast<const backend::CommandBufferGFX*>(_commandBuffer)->isFrameActive();
}

void Renderer::retireTexture(cc::IntrusivePtr<Texture2D> page, std::function<void()> done)
{
    auto* texture = page ? backend::UtilsGFX::getTexture(page->getBackendTexture()) : nullptr;
    if (!texture)
    {
        if (done)
            done();
        return;
    }
    const auto completed = std::make_shared<std::atomic_bool>(false);
    texture->setRetirementSignal(completed);
    page = nullptr;
    if (done)
        _textureRetirements.push_back({completed, std::move(done)});
    collectTextureRetirements();
}

void Renderer::collectTextureRetirements()
{
    if (_textureRetirements.empty())
        return;
    std::vector<std::function<void()>> ready;
    std::erase_if(_textureRetirements, [&ready](auto& retirement) {
        if (!retirement.completed->load(std::memory_order_acquire))
            return false;
        ready.push_back(std::move(retirement.callback));
        return true;
    });
    for (auto& callback : ready)
        callback();
}

bool Renderer::flushTextureUploads()
{
    auto* commands = static_cast<backend::CommandBufferGFX*>(_commandBuffer);
    auto uploads = std::move(_textureUploads);
    constexpr size_t maxRegionsPerCopy = 64;
    std::array<backend::CommandBufferGFX::TextureCopyRegion, maxRegionsPerCopy> regions;
    bool allEncoded = true;
    for (size_t first = 0; first < uploads.size();)
    {
        auto* texture = uploads[first].texture.get();
        size_t count = 0;
        while (count < regions.size() && first + count < uploads.size())
        {
            const auto& upload = uploads[first + count];
            if (upload.texture.get() != texture)
                break;
            // Overlapping writes require a separate transfer and its WAW barrier.
            const auto overlaps = [&upload](const auto& region) {
                return upload.x < region.x + region.width && region.x < upload.x + upload.width &&
                       upload.y < region.y + region.height && region.y < upload.y + upload.height;
            };
            if (std::any_of(regions.begin(), regions.begin() + count, overlaps))
                break;
            regions[count++] = {upload.x, upload.y, upload.width, upload.height, upload.pixels.data()};
        }
        const bool encoded = commands->encodeTextureUploads(texture, {regions.data(), count});
        allEncoded &= encoded;
        for (size_t index = first; index < first + count; ++index)
        {
            auto& upload = uploads[index];
            if (encoded)
                commands->keepAliveForSubmission(std::move(upload.lifetime));
            if (upload.onEncoded)
                upload.onEncoded(encoded);
        }
        first += count;
    }
    return allEncoded;
}

void Renderer::discardTextureUploads()
{
    auto uploads = std::move(_textureUploads);
    for (auto& upload : uploads)
    {
        if (upload.onEncoded)
            upload.onEncoded(false);
    }
}

GroupCommand* Renderer::getNextGroupCommand()
{
    if (_groupCommandPool.empty())
    {
        return new GroupCommand();
    }

    auto* command = _groupCommandPool.back();
    _groupCommandPool.pop_back();
    command->reset();

    return command;
}

void Renderer::pushGroup(int renderQueueID)
{
    CCASSERT(!_isRendering, "Cannot change render queue while rendering");
    _commandGroupStack.push(renderQueueID);
}

void Renderer::popGroup()
{
    CCASSERT(!_isRendering, "Cannot change render queue while rendering");
    _commandGroupStack.pop();
}

int Renderer::createRenderQueue()
{
    RenderQueue newRenderQueue;
    _renderGroups.emplace_back(newRenderQueue);
    return (int)_renderGroups.size() - 1;
}

void Renderer::processGroupCommand(GroupCommand* command)
{
    flush();

    int renderQueueID = ((GroupCommand*)command)->getRenderQueueID();

    pushStateBlock();
    // apply default state for all render queues
    setDepthTest(false);
    setDepthWrite(false);
    setCullMode(backend::CullMode::NONE);
    visitRenderQueue(_renderGroups[renderQueueID]);
    popStateBlock();
}

void Renderer::processRenderCommand(RenderCommand* command)
{
    const auto owned = _ownedCommands.find(command);
    if (owned != _ownedCommands.end())
    {
        if (!_recordOwnedCommands)
            return;
        static_cast<backend::CommandBufferGFX*>(_commandBuffer)->keepAliveForSubmission(owned->second);
    }

    auto commandType = command->getType();
    switch (commandType)
    {
    case RenderCommand::Type::TRIANGLES_COMMAND:
    {
        // flush other queues
        flush3D();

        auto cmd = static_cast<TrianglesCommand*>(command);

        // flush own queue when buffer is full
        if (_queuedTotalVertexCount + cmd->getVertexCount() > VBO_SIZE ||
            _queuedTotalIndexCount + cmd->getIndexCount() > INDEX_VBO_SIZE)
        {
            CCASSERT(cmd->getVertexCount() >= 0 && cmd->getVertexCount() < VBO_SIZE,
                     "VBO for vertex is not big enough, please break the data down or use customized render command");
            CCASSERT(cmd->getIndexCount() >= 0 && cmd->getIndexCount() < INDEX_VBO_SIZE,
                     "VBO for index is not big enough, please break the data down or use customized render command");
            drawBatchedTriangles();

            _queuedTotalIndexCount = _queuedTotalVertexCount = 0;
        }

        // queue it
        _queuedTriangleCommands.emplace_back(cmd);
        _queuedTotalVertexCount += cmd->getVertexCount();
        _queuedTotalIndexCount  += cmd->getIndexCount();
    }
    break;
    case RenderCommand::Type::MESH_COMMAND:
        flush2D();
        drawMeshCommand(command);
        break;
    case RenderCommand::Type::GROUP_COMMAND:
        processGroupCommand(static_cast<GroupCommand*>(command));
        _groupCommandPool.emplace_back(static_cast<GroupCommand*>(command));
        break;
    case RenderCommand::Type::CUSTOM_COMMAND:
        flush();
        drawCustomCommand(command);
        break;
    case RenderCommand::Type::CALLBACK_COMMAND:
    {
        flush();
        auto* callback = static_cast<CallbackCommand*>(command);
        callback->execute();
        if (owned == _ownedCommands.end())
            _callbackCommandsPool.emplace_back(callback);
        break;
    }
    default:
        assert(false);
        break;
    }
}

void Renderer::visitRenderQueue(RenderQueue& queue)
{
    //
    // Process Global-Z < 0 Objects
    //
    doVisitRenderQueue(queue.getSubQueue(RenderQueue::QUEUE_GROUP::GLOBALZ_NEG));

    //
    // Process Opaque Object
    //
    pushStateBlock();
    setDepthTest(true);  // enable depth test in 3D queue by default
    setDepthWrite(true);
    setCullMode(backend::CullMode::BACK);
    doVisitRenderQueue(queue.getSubQueue(RenderQueue::QUEUE_GROUP::OPAQUE_3D));

    //
    // Process 3D Transparent object
    //
    setDepthWrite(false);
    doVisitRenderQueue(queue.getSubQueue(RenderQueue::QUEUE_GROUP::TRANSPARENT_3D));
    popStateBlock();

    //
    // Process Global-Z = 0 Queue
    //
    doVisitRenderQueue(queue.getSubQueue(RenderQueue::QUEUE_GROUP::GLOBALZ_ZERO));

    //
    // Process Global-Z > 0 Queue
    //
    doVisitRenderQueue(queue.getSubQueue(RenderQueue::QUEUE_GROUP::GLOBALZ_POS));
}

void Renderer::doVisitRenderQueue(const std::vector<RenderCommand*>& renderCommands)
{
    for (const auto& command : renderCommands)
    {
        processRenderCommand(command);
    }
    flush();
}

void Renderer::render()
{
    // TODO: setup camera or MVP
    _isRendering = true;
    const bool uploadsEncoded = flushTextureUploads();
    _recordOwnedCommands = uploadsEncoded && isFrameActive();
    {
        // Process render commands
        // 1. Sort render commands based on ID
        for (auto&& renderqueue : _renderGroups)
        {
            renderqueue.sort();
        }
        visitRenderQueue(_renderGroups[0]);
    }
    clean();
    _isRendering = false;
}

bool Renderer::beginFrame()
{
    const bool active = _commandBuffer->beginFrame();
    collectTextureRetirements();
    return active;
}

void Renderer::endFrame()
{
    _commandBuffer->endFrame();
    collectTextureRetirements();

    _queuedTotalIndexCount  = 0;
    _queuedTotalVertexCount = 0;
    GlobalTriangleBufferPool.reuse();
}

void Renderer::discardFrame()
{
    // RenderTexture and other update-time producers may have queued pooled
    // commands even though scene traversal was skipped. Reclaim them without
    // executing their render callbacks; ordinary commands remain node-owned.
    for (auto& queue : _renderGroups)
    {
        for (ssize_t i = 0; i < queue.size(); ++i)
        {
            auto* command = queue[i];
            if (command->getType() == RenderCommand::Type::GROUP_COMMAND)
                _groupCommandPool.emplace_back(static_cast<GroupCommand*>(command));
            else if (command->getType() == RenderCommand::Type::CALLBACK_COMMAND)
            {
                auto* callback = static_cast<CallbackCommand*>(command);
                if (_ownedCommands.count(command))
                    continue; // clean() returns owned callbacks to the pool.
                callback->reset();
                _callbackCommandsPool.emplace_back(callback);
            }
        }
    }
    clean();
    discardTextureUploads();
    clearDrawStats();
    const bool canPollRetirements = !_textureRetirements.empty() && gfx::Device::getInstance();
    if (canPollRetirements)
    {
        gfx::Device::getInstance()->pollGpuCompletions(false);
        collectTextureRetirements();
    }
    static_cast<backend::CommandBufferGFX*>(_commandBuffer)->collectGpuCompletions(!canPollRetirements);
    _queuedTotalIndexCount = 0;
    _queuedTotalVertexCount = 0;
    GlobalTriangleBufferPool.reuse();
}

void Renderer::clean()
{
    // Clear render group
    for (size_t j = 0, size = _renderGroups.size(); j < size; j++)
    {
        // commands are owned by nodes
        //  for (const auto &cmd : _renderGroups[j])
        //  {
        //      cmd->releaseToCommandPool();
        //  }
        _renderGroups[j].clear();
    }

    // Clear batch commands
    _queuedTriangleCommands.clear();
    // Include commands skipped by an inactive frame, unvisited group or shutdown.
    for (const auto& entry : _ownedCommands)
    {
        if (entry.first->getType() == RenderCommand::Type::CALLBACK_COMMAND)
        {
            auto* callback = static_cast<CallbackCommand*>(entry.first);
            callback->func = nullptr;
            _callbackCommandsPool.emplace_back(callback);
        }
    }
    _ownedCommands.clear();
    _commandOwners.clear();
}

void Renderer::setDepthTest(bool value)
{
    if (value)
    {
        _currentRT->addFlag(TargetBufferFlags::DEPTH);
        _dsDesc.addFlag(DepthStencilFlags::DEPTH_TEST);
    }
    else
    {
        _currentRT->removeFlag(TargetBufferFlags::DEPTH);
        _dsDesc.removeFlag(DepthStencilFlags::DEPTH_TEST);
    }
}

void Renderer::setStencilTest(bool value)
{
    if (value)
    {
        _currentRT->addFlag(TargetBufferFlags::STENCIL);
        _dsDesc.addFlag(DepthStencilFlags::STENCIL_TEST);
    }
    else
    {
        _currentRT->removeFlag(TargetBufferFlags::STENCIL);
        _dsDesc.removeFlag(DepthStencilFlags::STENCIL_TEST);
    }
}

void Renderer::setDepthWrite(bool value)
{
    if (value)
        _dsDesc.addFlag(DepthStencilFlags::DEPTH_WRITE);
    else
        _dsDesc.removeFlag(DepthStencilFlags::DEPTH_WRITE);
}

void Renderer::setDepthCompareFunction(backend::CompareFunction func)
{
    _dsDesc.depthCompareFunction = func;
}

backend::CompareFunction Renderer::getDepthCompareFunction() const
{
    return _dsDesc.depthCompareFunction;
}

bool Renderer::Renderer::getDepthTest() const
{
    return bitmask::any(_dsDesc.flags, DepthStencilFlags::DEPTH_TEST);
}

bool Renderer::getStencilTest() const
{
    return bitmask::any(_dsDesc.flags, DepthStencilFlags::STENCIL_TEST);
}

bool Renderer::getDepthWrite() const
{
    return bitmask::any(_dsDesc.flags, DepthStencilFlags::DEPTH_WRITE);
}

void Renderer::setStencilCompareFunction(backend::CompareFunction func, unsigned int ref, unsigned int readMask)
{
    _dsDesc.frontFaceStencil.stencilCompareFunction = func;
    _dsDesc.backFaceStencil.stencilCompareFunction  = func;

    _dsDesc.frontFaceStencil.readMask = readMask;
    _dsDesc.backFaceStencil.readMask  = readMask;

    _stencilRef = ref;
}

void Renderer::setStencilOperation(backend::StencilOperation stencilFailureOp, backend::StencilOperation depthFailureOp,
                                   backend::StencilOperation stencilDepthPassOp)
{
    _dsDesc.frontFaceStencil.stencilFailureOperation = stencilFailureOp;
    _dsDesc.backFaceStencil.stencilFailureOperation  = stencilFailureOp;

    _dsDesc.frontFaceStencil.depthFailureOperation = depthFailureOp;
    _dsDesc.backFaceStencil.depthFailureOperation  = depthFailureOp;

    _dsDesc.frontFaceStencil.depthStencilPassOperation = stencilDepthPassOp;
    _dsDesc.backFaceStencil.depthStencilPassOperation  = stencilDepthPassOp;
}

void Renderer::setStencilWriteMask(unsigned int mask)
{
    _dsDesc.frontFaceStencil.writeMask = mask;
    _dsDesc.backFaceStencil.writeMask  = mask;
}

backend::StencilOperation Renderer::getStencilFailureOperation() const
{
    return _dsDesc.frontFaceStencil.stencilFailureOperation;
}

backend::StencilOperation Renderer::getStencilPassDepthFailureOperation() const
{
    return _dsDesc.frontFaceStencil.depthFailureOperation;
}

backend::StencilOperation Renderer::getStencilDepthPassOperation() const
{
    return _dsDesc.frontFaceStencil.depthStencilPassOperation;
}

backend::CompareFunction Renderer::getStencilCompareFunction() const
{
    return _dsDesc.depthCompareFunction;
}

unsigned int Renderer::getStencilReadMask() const
{
    return _dsDesc.frontFaceStencil.readMask;
}

unsigned int Renderer::getStencilWriteMask() const
{
    return _dsDesc.frontFaceStencil.writeMask;
}

unsigned int Renderer::getStencilReferenceValue() const
{
    return _stencilRef;
}

void Renderer::setDepthStencilDesc(const backend::DepthStencilDescriptor& dsDesc)
{
    _dsDesc = dsDesc;
}

const backend::DepthStencilDescriptor& Renderer::getDepthStencilDesc() const
{
    return _dsDesc;
}

void Renderer::setViewPort(int x, int y, unsigned int w, unsigned int h)
{
    _viewport.x = x;
    _viewport.y = y;
    _viewport.w = w;
    _viewport.h = h;
}

static bool canShareQuadBuffers(const std::vector<TrianglesCommand*>& commands, int batches)
{
    // Small queues already upload only a few buffers. Keep the fast path
    // within one render pass and the address range of a uint16_t index.
    constexpr int minBatches = 64;
    if (batches < minBatches || commands.size() > Renderer::VBO_SIZE / 4 ||
        gfx::Device::getInstance()->getGfxAPI() != gfx::API::VULKAN)
        return false;

    for (auto* cmd : commands)
    {
        if (cmd->isSkipBatching() || cmd->getVertexCount() != 4 || cmd->getIndexCount() != 6)
            return false;
        // A uniform callback may modify geometry belonging to a later draw.
        const auto* state = cmd->getPipelineDescriptor().programState;
        if (!state || !state->getCallbackUniforms().empty() ||
            !static_cast<backend::ProgramGFX*>(state->getProgram())->canRebaseVertexIndices())
            return false;
        const auto* indices = cmd->getIndices();
        if (std::any_of(indices, indices + 6, [](uint16_t index) { return index >= 4; }))
            return false;
    }
    return true;
}

void Renderer::drawBatchedTriangles()
{
    if (_queuedTriangleCommands.empty())
        return;

    /************** 1: Setup up vertices/indices *************/

    _triBatchesToDraw[0].indicesToDraw = 0;
    _triBatchesToDraw[0].cmd           = nullptr;

    int batchesTotal   = 0;
    int prevMaterialID = -1;
    bool firstCommand  = true;

    for (const auto& cmd : _queuedTriangleCommands)
    {
        auto currentMaterialID = cmd->getMaterialID();
        const bool indicesFull = _triBatchesToDraw[batchesTotal].indicesToDraw + cmd->getIndexCount() >= (1u << 16);
        const bool batchable = !cmd->isSkipBatching() && !indicesFull;

        // in the same batch ?
        if (batchable && (prevMaterialID == currentMaterialID || firstCommand))
        {
            CC_ASSERT((firstCommand || _triBatchesToDraw[batchesTotal].cmd->getMaterialID() == cmd->getMaterialID()) &&
                      "argh... error in logic");
            if (_triBatchesToDraw[batchesTotal].indicesToDraw == 0)
                _triBatchesToDraw[batchesTotal].cmds = {cmd};
            else
                _triBatchesToDraw[batchesTotal].cmds.push_back(cmd);
            _triBatchesToDraw[batchesTotal].indicesToDraw += cmd->getIndexCount();
            _triBatchesToDraw[batchesTotal].cmd           = cmd;
        }
        else
        {
            // is this the first one?
            if (!firstCommand)
            {
                batchesTotal++;
            }

            _triBatchesToDraw[batchesTotal].cmd           = cmd;
            _triBatchesToDraw[batchesTotal].cmds          = {cmd};
            _triBatchesToDraw[batchesTotal].indicesToDraw = (int)cmd->getIndexCount();

            // is this a single batch ? Prevent creating a batch group then
            if (!batchable)
                currentMaterialID = -1;
        }

        // capacity full ?
        if (batchesTotal + 1 >= _triBatchesToDrawCapacity)
        {
            int newSize           = _triBatchesToDrawCapacity * 1.4;
            auto triBatchesToDraw = new TriBatchToDraw[newSize];
            for (int i = 0; i < _triBatchesToDrawCapacity; ++i)
                triBatchesToDraw[i] = _triBatchesToDraw[i];
            delete[] _triBatchesToDraw;
            _triBatchesToDraw         = triBatchesToDraw;
            _triBatchesToDrawCapacity = newSize;
        }

        prevMaterialID = currentMaterialID;
        firstCommand   = false;
    }
    batchesTotal++;

    /************** 2: Draw *************/
    beginRenderPass();

    const auto upload = [](const std::vector<TrianglesCommand*>& commands)
    {
        size_t vTotal  = 0;
        size_t iTotal  = 0;
        for (auto* c : commands)
        {
            vTotal += c->getVertexCount();
            iTotal += c->getIndexCount();
        }
        const auto vbuffer = GlobalTriangleBufferPool.nextVertexData(vTotal);
        const auto ibuffer = GlobalTriangleBufferPool.nextIndexData(iTotal);
        size_t vCurrent    = 0;
        size_t iCurrent    = 0;
        for (auto* c : commands)
        {
            const auto vcount = c->getVertexCount();
            const auto icount = c->getIndexCount();
            memcpy(vbuffer + vCurrent, c->getVertices(), sizeof(V3F_C4B_T2F) * vcount);
            if (!c->isSkipModelView())
            {
                const auto& modelView = c->getModelView();
                for (size_t j = 0; j < vcount; ++j)
                    modelView.transformPoint(&((vbuffer + vCurrent + j)->vertices));
            }
            const auto indices = c->getIndices();
            for (size_t j = 0; j < icount; ++j)
                ibuffer[iCurrent + j] = vCurrent + indices[j];
            vCurrent += vcount;
            iCurrent += icount;
        }
        auto b = GlobalTriangleBufferPool.nextBuffer(vTotal, iTotal);
        b.vb->updateData(vbuffer, sizeof(V3F_C4B_T2F) * vTotal);
        b.ib->updateData(ibuffer, sizeof(uint16_t) * iTotal);
        return b;
    };

    // Share only the upload. Each material keeps its own draw and state in
    // submission order. drawElements takes a byte offset into the index buffer.
    const bool shared = canShareQuadBuffers(_queuedTriangleCommands, batchesTotal);
    TriangleBufferPool::TriangleBuffer b;
    if (shared)
        b = upload(_queuedTriangleCommands);
    size_t offset = 0;
    for (int i = 0; i < batchesTotal; ++i)
    {
        const auto& tb = _triBatchesToDraw[i];
        if (!shared)
            b = upload(tb.cmds);
        _commandBuffer->setVertexBuffer(b.vb);
        _commandBuffer->setIndexBuffer(b.ib);
        auto& pipelineDescriptor = tb.cmd->getPipelineDescriptor();
        _commandBuffer->updatePipelineState(_currentRT, pipelineDescriptor);
        _commandBuffer->setProgramState(pipelineDescriptor.programState);
        _commandBuffer->drawElements(backend::PrimitiveType::TRIANGLE, backend::IndexFormat::U_SHORT, tb.indicesToDraw,
                                     offset);
        if (shared)
            offset += tb.indicesToDraw * sizeof(uint16_t);

        _drawnBatches++;
        _drawnVertices += tb.indicesToDraw;
    }

    endRenderPass();
    /************** 3: Cleanup *************/
    _queuedTriangleCommands.clear();
}

void Renderer::drawCustomCommand(RenderCommand* command)
{
    auto cmd = static_cast<CustomCommand*>(command);

    if (cmd->getBeforeCallback())
        cmd->getBeforeCallback()();

    beginRenderPass();
    _commandBuffer->setVertexBuffer(cmd->getVertexBuffer());

    _commandBuffer->updatePipelineState(_currentRT, cmd->getPipelineDescriptor());
    _commandBuffer->setProgramState(cmd->getPipelineDescriptor().programState);

    auto drawType = cmd->getDrawType();
    _commandBuffer->setLineWidth(cmd->getLineWidth());
    if (CustomCommand::DrawType::ELEMENT == drawType)
    {
        _commandBuffer->setIndexBuffer(cmd->getIndexBuffer());
        _commandBuffer->drawElements(cmd->getPrimitiveType(), cmd->getIndexFormat(), cmd->getIndexDrawCount(),
                                     cmd->getIndexDrawOffset(), cmd->isWireframe());
        _drawnVertices += cmd->getIndexDrawCount();
    }
    else
    {
        _commandBuffer->drawArrays(cmd->getPrimitiveType(), cmd->getVertexDrawStart(), cmd->getVertexDrawCount(),
                                   cmd->isWireframe());
        _drawnVertices += cmd->getVertexDrawCount();
    }
    _drawnBatches++;
    endRenderPass();

    if (cmd->getAfterCallback())
        cmd->getAfterCallback()();
}

void Renderer::drawMeshCommand(RenderCommand* command)
{
    // MeshCommand and CustomCommand are identical while rendering.
    drawCustomCommand(command);
}

void Renderer::flush()
{
    flush2D();
    flush3D();
}

void Renderer::flush2D()
{
    flushTriangles();
}

void Renderer::flush3D()
{
    // TODO 3d instanced rendering
    // https://learnopengl.com/Advanced-OpenGL/Instancing
}

void Renderer::flushTriangles()
{
    drawBatchedTriangles();
}

// helpers
bool Renderer::checkVisibility(const Mat4& transform, const Vec2& size)
{
    auto director = Director::getInstance();
    auto scene    = director->getRunningScene();

    // If draw to Rendertexture, return true directly.
    //  only cull the default camera. The culling algorithm is valid for default camera.
    if (!scene || (scene && scene->_defaultCamera != Camera::getVisitingCamera()))
        return true;

    Rect visibleRect(director->getVisibleOrigin(), director->getVisibleSize());

    // transform center point to screen space
    float hSizeX = size.width / 2;
    float hSizeY = size.height / 2;
    Vec3 v3p(hSizeX, hSizeY, 0);
    transform.transformPoint(&v3p);
    Vec2 v2p = Camera::getVisitingCamera()->projectToBottomLeft(v3p);

    // convert content size to world coordinates
    float wshw = std::max(fabsf(hSizeX * transform.m[0] + hSizeY * transform.m[4]),
                          fabsf(hSizeX * transform.m[0] - hSizeY * transform.m[4]));
    float wshh = std::max(fabsf(hSizeX * transform.m[1] + hSizeY * transform.m[5]),
                          fabsf(hSizeX * transform.m[1] - hSizeY * transform.m[5]));

    // enlarge visible rect half size in screen coord
    visibleRect.origin.x    -= wshw;
    visibleRect.origin.y    -= wshh;
    visibleRect.size.width  += wshw * 2;
    visibleRect.size.height += wshh * 2;
    bool ret                = visibleRect.containsPoint(v2p);
    return ret;
}

void Renderer::readPixels(backend::RenderTarget* rt,
                          std::function<void(const backend::PixelBufferDescriptor&)> callback)
{
    assert(!!rt);
    // read pixels from screen, metal renderer backend: screen texture must not be a framebufferOnly
    if (rt == _defaultRT)
        backend::Device::getInstance()->setFrameBufferOnly(false);

    _commandBuffer->readPixels(rt, std::move(callback));
}

void Renderer::beginRenderPass()
{
    // CommandBufferGFX::beginRenderPass requires viewport
    _commandBuffer->setViewport(_viewport.x, _viewport.y, _viewport.w, _viewport.h);
    _commandBuffer->beginRenderPass(_currentRT, _renderPassDesc);
    _commandBuffer->updateDepthStencilState(_dsDesc);
    _commandBuffer->setStencilReferenceValue(_stencilRef);
    _commandBuffer->setCullMode(_cullMode);
    _commandBuffer->setWinding(_winding);
    _commandBuffer->setScissorRect(_scissorState.isEnabled, _scissorState.rect.x, _scissorState.rect.y,
                                   _scissorState.rect.width, _scissorState.rect.height);
}

void Renderer::endRenderPass()
{
    _commandBuffer->endRenderPass();
}

void Renderer::clear(ClearFlag flags, const Color4F& color, float depth, unsigned int stencil, float globalOrder)
{
    clearOwned(flags, color, depth, stencil, globalOrder, {});
}

void Renderer::clearOwned(ClearFlag flags, const Color4F& color, float depth, unsigned int stencil, float globalOrder,
                          std::shared_ptr<void> lifetime)
{
    _clearFlag = flags;
    auto clearPass = [=]() {
        backend::RenderPassDescriptor descriptor;

        descriptor.flags.clear = flags;
        if (bitmask::any(flags, ClearFlag::COLOR))
        {
            _clearColor                = color;
            descriptor.clearColorValue = {color.r, color.g, color.b, color.a};
        }

        if (bitmask::any(flags, ClearFlag::DEPTH))
            descriptor.clearDepthValue = depth;

        if (bitmask::any(flags, ClearFlag::STENCIL))
            descriptor.clearStencilValue = stencil;

        // A clear can be the first pass after RenderTexture selects its viewport.
        _commandBuffer->setViewport(_viewport.x, _viewport.y, _viewport.w, _viewport.h);
        _commandBuffer->beginRenderPass(_currentRT, descriptor);
        _commandBuffer->endRenderPass();
    };
    if (lifetime)
        addOwnedCallbackCommand(std::move(clearPass), std::move(lifetime), globalOrder);
    else
        addCallbackCommand(std::move(clearPass), globalOrder);
}

CallbackCommand* Renderer::nextCallbackCommand()
{
    CallbackCommand* cmd = nullptr;
    if (!_callbackCommandsPool.empty())
    {
        cmd = _callbackCommandsPool.back();
        cmd->reset();
        _callbackCommandsPool.pop_back();
    }
    else
        cmd = new CallbackCommand();
    return cmd;
}

const Color4F& Renderer::getClearColor() const
{
    return _clearColor;
}

float Renderer::getClearDepth() const
{
    return _renderPassDesc.clearDepthValue;
}

unsigned int Renderer::getClearStencil() const
{
    return _renderPassDesc.clearStencilValue;
}

ClearFlag Renderer::getClearFlag() const
{
    return _clearFlag;
}

RenderTargetFlag Renderer::getRenderTargetFlag() const
{
    return _currentRT->getTargetFlags();
}

void Renderer::setScissorTest(bool enabled)
{
    _scissorState.isEnabled = enabled;
}

bool Renderer::getScissorTest() const
{
    return _scissorState.isEnabled;
}

const ScissorRect& Renderer::getScissorRect() const
{
    return _scissorState.rect;
}

void Renderer::setScissorRect(float x, float y, float width, float height)
{
    _scissorState.rect.x      = x;
    _scissorState.rect.y      = y;
    _scissorState.rect.width  = width;
    _scissorState.rect.height = height;
}

void Renderer::pushStateBlock()
{
    StateBlock block;
    block.depthTest  = getDepthTest();
    block.depthWrite = getDepthWrite();
    block.cullMode   = getCullMode();
    _stateBlockStack.emplace_back(block);
}

void Renderer::popStateBlock()
{
    auto& block = _stateBlockStack.back();
    setDepthTest(block.depthTest);
    setDepthWrite(block.depthWrite);
    setCullMode(block.cullMode);
    _stateBlockStack.pop_back();
}

NS_CC_END
