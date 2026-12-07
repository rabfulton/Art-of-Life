#pragma once

#include "model.hpp"
#include <SDL3/SDL.h>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include <deque>

namespace al {
struct Rect { float x, y, w, h; };
struct Camera { float x = WorldWidth / 2, y = WorldHeight / 2, zoom = 1; };
struct UiVertex { float x, y, u, v, r, g, b, a; };
static_assert(sizeof(UiVertex)==32);
struct View { float x, y, width, height; };
struct FrameMetrics { double swapWaitMs{}, recordMs{}, submitMs{}; };
View cameraView(const Camera& camera, const Rect& canvas);

class GpuUnavailable : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

template<class T> using Resource = std::unique_ptr<T, std::function<void(T*)>>;

class Gpu {
public:
    explicit Gpu(SDL_Window* window, bool debug);
    ~Gpu();
    Gpu(const Gpu&) = delete;
    Gpu& operator=(const Gpu&) = delete;
    void seed(const std::vector<Particle>& particles, bool resetEnvironment = true, unsigned slotCapacity = 0,
              const ResourceField* environment = nullptr);
    void frame(unsigned ticks, const Parameters& params, const Camera& camera, int mode,
               int width, int height, Rect canvas, const std::vector<UiVertex>& overlay, bool darkMode = true,bool plantsVisible = true);
    void advance(unsigned ticks, const Parameters& params);
    std::vector<Particle> readParticles();
    ResourceField readResources();
    EcologyStats readEcologyStats();
    void requestEcologyStats();
    std::optional<EcologyStats> pollEcologyStats();
    unsigned capacity() const { return count_; }
    void requestInspection(std::uint64_t tick);
    void discardInspection() { inspectionDiscarded_=true; }
    struct Snapshot { std::vector<Particle> particles; std::uint64_t tick; };
    std::optional<Snapshot> pollInspection();
    void capture(const std::string& path);
    std::string driver() const;
    std::string deviceName() const;
    std::string deviceDriver() const;
    const FrameMetrics& frameMetrics() const { return frameMetrics_; }
private:
    Resource<SDL_GPUDevice> device_;
    Resource<SDL_Window> claim_;
    SDL_Window* window_{};
    Resource<SDL_GPUBuffer> particles_[2], heads_, links_, social_, idTable_, programs_, proposals_, perception_, resources_, resourcesNext_, uiBuffer_;
    Resource<SDL_GPUBuffer> ecologyStats_;
    Resource<SDL_GPUTransferBuffer> uiUpload_;
    Resource<SDL_GPUComputePipeline> clear_, index_, perceive_, neural_, transport_, supply_, plants_, demand_, allocate_, simulate_;
    Resource<SDL_GPUComputePipeline> ecologyReset_, ecologyClassify_, ecologyScatter_, ecologyFinish_;
    Resource<SDL_GPUTransferBuffer> statsDownload_;
    SDL_GPUFence* statsFence_{};
    std::uint64_t statsGeneration_{};
    Resource<SDL_GPUTransferBuffer> inspectDownload_;
    SDL_GPUFence* inspectFence_{};
    unsigned inspectCount_{};
    bool inspectionDiscarded_{};
    std::uint64_t inspectTick_{}, inspectGeneration_{}, generation_{};
    Resource<SDL_GPUGraphicsPipeline> splat_, composite_, overlay_;
    Resource<SDL_GPUSampler> sampler_, fontSampler_;
    Resource<SDL_GPUTexture> density_, output_, font_;
    unsigned current_{}, count_{};
    bool environmentInitialized_{};
    bool ecology_{};
    std::deque<SDL_GPUFence*> advanceFences_;
    FrameMetrics frameMetrics_;
    int width_{}, height_{}, canvasWidth_{}, canvasHeight_{};
    unsigned inspectCapacity_{};
    std::shared_ptr<const ControllerLibrary> uploadedControllers_;
    void encodeTicks(SDL_GPUCommandBuffer* cmd, unsigned ticks, const Parameters& params);
    void resize(int width, int height, int canvasWidth, int canvasHeight);
    Resource<SDL_GPUBuffer> buffer(unsigned size, SDL_GPUBufferUsageFlags usage);
    Resource<SDL_GPUTransferBuffer> transfer(unsigned size, SDL_GPUTransferBufferUsage usage);
    Resource<SDL_GPUTexture> texture(int width, int height, SDL_GPUTextureFormat format);
    Resource<SDL_GPUShader> shader(const char* name, SDL_GPUShaderStage stage, unsigned storage, unsigned uniforms, unsigned samplers = 0);
    Resource<SDL_GPUComputePipeline> compute(const char* name, unsigned reads, unsigned writes);
    Resource<SDL_GPUGraphicsPipeline> graphics(SDL_GPUShader* vert, SDL_GPUShader* frag,
        SDL_GPUTextureFormat format, bool additive, bool ui = false);
};
} // namespace al
