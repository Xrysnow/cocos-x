#pragma once

#include "GLES3Device.h"
#include "GLES3GPUObjects.h"
#include "GLES3Texture.h"
#include <climits>
#include <condition_variable>
#include <list>
#include <mutex>
#include <thread>
#include <vector>

namespace cc {
namespace gfx {

// The primary context copies at the requested point in the command stream.
// Only the private texture and fence cross contexts. The writer never calls GL.
class GLES3TargetCapture final {
    struct Job {
        uint32_t width, height;
        GLES3Device::TargetCapture consume;
        GLuint texture{};
        GLsync fence{};
        std::vector<uint8_t> pixels;

        void release() {
            if (fence) glDeleteSync(fence);
            if (texture) glDeleteTextures(1, &texture);
            fence = nullptr;
            texture = 0;
        }
    };

    // Each request allocates one node before recording any GL work.
    using Jobs = std::list<Job>;
    struct Queue {
        Jobs jobs;
        std::mutex mutex;
        std::condition_variable ready;
        bool closed{false};

        void push(Jobs &node) {
            {
                std::lock_guard lock(mutex);
                jobs.splice(jobs.end(), node);
            }
            ready.notify_one();
        }

        bool pop(Jobs &node) {
            std::unique_lock lock(mutex);
            ready.wait(lock, [this] { return closed || !jobs.empty(); });
            if (jobs.empty()) return false;
            node.splice(node.end(), jobs, jobs.begin());
            return true;
        }

        void close() {
            {
                std::lock_guard lock(mutex);
                closed = true;
            }
            ready.notify_one();
        }
    };

public:
    explicit GLES3TargetCapture(GLES3GPUContext &gpu) : _gpu(gpu), _lost(gpu.lost) {}

    ~GLES3TargetCapture() {
        _copies.close();
        if (_reader.joinable()) _reader.join();
        _images.close();
        if (_writer.joinable()) _writer.join();
        // Only a failed EGL setup can leave nodes behind. Both workers have
        // stopped, so the primary context owns these handles again.
        if (!_copies.jobs.empty() && !_lost && (eglGetCurrentContext() != EGL_NO_CONTEXT || _gpu.bindContext(true))) {
            for (auto &job : _copies.jobs) job.release();
        }
    }

    bool setupFailed() const { return _setupFailed.load(); }

    bool start() {
        if (!glFenceSync || !glClientWaitSync || !glDeleteSync || !glCopyTexSubImage2D || !glTexStorage2D)
            return false;
        // EGL setup can take several frames on desktop translation layers.
        _reader = std::thread([this] { readLoop(_gpu); });
        _writer = std::thread([this] {
            Jobs node;
            while (_images.pop(node)) {
                auto &job = node.front();
                try {
                    if (!_lost) job.consume(job.pixels.data(), job.width, job.height, _lost);
                } catch (...) {
                    CC_LOG_ERROR("GLES3 offscreen save: encoding failed");
                }
                node.clear();
            }
        });
        return true;
    }

    void submit(const GLES3Texture &source, GLES3Device::TargetCapture consume) {
        if (setupFailed()) return;
        Jobs node;
        auto &job = node.emplace_back(Job{source.getWidth(), source.getHeight(), std::move(consume), 0, nullptr, {}});
        if (!_lost && snapshot(source.gpuTexture()->glTexture, job)) {
            _copies.push(node);
        } else if (!_lost) {
            job.release();
        }
    }

private:
    bool succeeded() {
        const auto error = glGetError();
        if (error == GL_CONTEXT_LOST) _lost = true;
        return error == GL_NO_ERROR && !_lost;
    }

    bool snapshot(GLuint source, Job &job) {
        // A private read FBO leaves cached draw bindings, read-buffer selectors
        // and pixel-pack state untouched, even if the target is drawn again.
        GLint read{}, texture{};
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture);
        if (!succeeded()) return false;
        GLuint fbo{};
        glGenFramebuffers(1, &fbo);
        if (!fbo) return false;
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, source, 0);
        bool copied = false;
        if (succeeded() && glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE) {
            glGenTextures(1, &job.texture);
            if (job.texture) {
                glBindTexture(GL_TEXTURE_2D, job.texture);
                glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, job.width, job.height);
                if (succeeded()) {
                    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, job.width, job.height);
                    copied = true;
                }
                glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture));
            }
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(read));
        glDeleteFramebuffers(1, &fbo);
        if (!succeeded() || !copied) return false;
        job.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        glFlush();
        return succeeded() && job.fence;
    }

    bool read(Job &job) {
        for (int i = 0; i < 100 && !_lost; ++i) {
            const auto status = glClientWaitSync(job.fence, 0, 50000000);
            if (status == GL_TIMEOUT_EXPIRED) continue;
            if ((status != GL_ALREADY_SIGNALED && status != GL_CONDITION_SATISFIED) || _lost) return false;
            job.pixels.resize(size_t(job.width) * job.height * 4);
            // Bind after the fence so that this context sees the completed copy.
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, job.texture, 0);
            const bool complete = glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            if (complete)
                glReadPixels(0, 0, job.width, job.height, GL_RGBA, GL_UNSIGNED_BYTE, job.pixels.data());
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
            return complete;
        }
        return false;
    }

    void readLoop(const GLES3GPUContext &gpu) {
        const auto display = gpu.eglDisplay;
        const EGLint size[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
        const auto context = eglBindAPI(EGL_OPENGL_ES_API)
            ? eglCreateContext(display, gpu.eglConfig, gpu.eglDefaultContext, gpu.eglAttributes.data()) : EGL_NO_CONTEXT;
        const auto surface = context ? eglCreatePbufferSurface(display, gpu.eglConfig, size) : EGL_NO_SURFACE;
        const bool bound = surface && eglMakeCurrent(display, surface, surface, context);
        GLuint fbo{};
        if (bound) {
            glGenFramebuffers(1, &fbo);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        } else if (eglGetError() == EGL_CONTEXT_LOST) {
            _lost = true;
        }
        const bool ready = bound && fbo && succeeded();
        if (!ready) _setupFailed = true;
        Jobs node;
        while (ready && _copies.pop(node)) {
            auto &job = node.front();
            bool ok = false;
            try {
                ok = read(job);
            } catch (...) {
                CC_LOG_ERROR("GLES3 offscreen save: readback allocation failed");
            }
            if (!_lost && succeeded() && ok) {
                job.release();
                _images.push(node);
            } else {
                if (!_lost) job.release();
                node.clear();
            }
        }
        if (bound) {
            if (fbo && !_lost) glDeleteFramebuffers(1, &fbo);
            eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        }
        if (surface) eglDestroySurface(display, surface);
        if (context) eglDestroyContext(display, context);
    }

    GLES3GPUContext &_gpu;
    std::atomic_bool &_lost;
    std::atomic_bool _setupFailed{false};
    Queue _copies, _images;
    std::thread _reader, _writer;
};

} // namespace gfx
} // namespace cc
