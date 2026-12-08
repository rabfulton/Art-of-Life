#include "gpu.hpp"
#include <bit>
#include "font.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace al {
namespace {
[[noreturn]] void fail(const std::string& context) { throw std::runtime_error(context + ": " + SDL_GetError()); }
template<class T> T* checked(T* p, const char* context) { if (!p) fail(context); return p; }
void checked(bool result, const char* context) { if (!result) fail(context); }

std::vector<Uint8> loadShader(const char* name) {
    const char* base = SDL_GetBasePath();
    if (!base) fail("locate executable directory");
    const auto path = std::filesystem::path(base) / "shaders" / (std::string(name) + ".spv");
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in) throw std::runtime_error("cannot open shader: " + path.string());
    const auto length = in.tellg();
    if (length <= 0 || static_cast<std::uint64_t>(length) % 4 != 0) throw std::runtime_error("invalid shader: " + path.string());
    std::vector<Uint8> code(static_cast<std::size_t>(length));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(code.data()), length)) throw std::runtime_error("cannot read shader: " + path.string());
    return code;
}

struct alignas(16) SimUniforms {
    std::array<Uint32,4> counts;
    std::array<float,4> world;
    std::array<float,4> dynamics;
    std::array<float,16> interaction;
    std::array<float,4> mechanics;
    std::array<float,4> regulation;
    std::array<float,4> energetics;
    std::array<float,4> feeding;
    std::array<float,4> behavior;
    std::array<float,4> lifecycle;
    std::array<float,4> recycling;
    std::array<float,4> development;
    std::array<float,4> habitat;
    std::array<float,4> structural;
    std::array<float,4> controller;
    std::array<float,4> reproduction;
};
static_assert(sizeof(SimUniforms) == 304);
constexpr unsigned UiCapacity = 4 * 1024 * 1024;
}

View cameraView(const Camera& camera, const Rect& canvas) {
    const float aspect = canvas.w / canvas.h;
    const float width = std::max(WorldWidth, WorldHeight * aspect) * 1.06f / camera.zoom;
    return {camera.x, camera.y, width, width / aspect};
}

Gpu::Gpu(SDL_Window* window, bool debug)
    : device_(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, debug, "vulkan"), SDL_DestroyGPUDevice), window_(window) {
    if (!device_) throw GpuUnavailable(std::string("Vulkan device unavailable: ") + SDL_GetError());
    if (window_) {
        checked(SDL_ClaimWindowForGPUDevice(device_.get(), window_), "claim GPU window");
        auto* claimedDevice = device_.get();
        claim_ = {window_, [claimedDevice](auto* w) { SDL_ReleaseWindowFromGPUDevice(claimedDevice, w); }};
    }
    auto* d = device_.get();
    heads_ = buffer(static_cast<unsigned>((WorldWidth / 4) * (WorldHeight / 4)) * sizeof(Uint32),
        SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE);
    social_=buffer(sizeof(SocialField),SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE);
    programs_=buffer(sizeof(ControllerProgram),SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ);
    uiBuffer_ = buffer(UiCapacity, SDL_GPU_BUFFERUSAGE_VERTEX);
    uiUpload_ = transfer(UiCapacity, SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD);
    clear_ = compute("clear.comp", 0, 3);
    index_ = compute("index.comp", 1, 4);
    perceive_ = compute("perceive.comp", 4, 1);
    neural_=compute("neural.comp",4,1);
    transport_ = compute("transport.comp",4,1);
    supply_ = compute("resources.comp",0,1);
    plants_=compute("plants.comp",1,1);
    demand_ = compute("demand.comp",1,1);
    allocate_ = compute("allocate.comp",0,1);
    simulate_ = compute("simulate.comp", 7, 1);
    ecologyReset_=compute("ecology_reset.comp",0,2);
    ecologyClassify_=compute("ecology_classify.comp",0,3);
    ecologyScatter_=compute("ecology_scatter.comp",1,2);
    ecologyFinish_=compute("ecology_finish.comp",0,1);
    ecologyStats_=buffer(sizeof(EcologyStats),SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE);
    resources_ = buffer(sizeof(ResourceField),SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ);
    resourcesNext_ = buffer(sizeof(ResourceField),SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ);
    auto pv = shader("particles.vert", SDL_GPU_SHADERSTAGE_VERTEX, 1, 1);
    auto df = shader("density.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
    splat_ = graphics(pv.get(), df.get(), SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, true);
    auto fv = shader("fullscreen.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
    auto cf = shader("composite.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1, 1);
    composite_ = graphics(fv.get(), cf.get(), SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, false);
    auto uv = shader("overlay.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
    auto uf = shader("overlay.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0,1);
    overlay_ = graphics(uv.get(), uf.get(), SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, false, true);
    SDL_GPUSamplerCreateInfo si{};
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler_ = {checked(SDL_CreateGPUSampler(d, &si), "create sampler"), [d](auto* p) { SDL_ReleaseGPUSampler(d, p); }};
    si.min_filter=si.mag_filter=SDL_GPU_FILTER_NEAREST;
    fontSampler_={checked(SDL_CreateGPUSampler(d,&si),"create font sampler"),[d](auto* p){SDL_ReleaseGPUSampler(d,p);}};
    SDL_GPUTextureCreateInfo fi{};
    fi.type=SDL_GPU_TEXTURETYPE_2D; fi.format=SDL_GPU_TEXTUREFORMAT_R8_UNORM; fi.usage=SDL_GPU_TEXTUREUSAGE_SAMPLER;
    fi.width=FontWidth; fi.height=FontHeight; fi.layer_count_or_depth=fi.num_levels=1;
    font_={checked(SDL_CreateGPUTexture(d,&fi),"create font atlas"),[d](auto* p){SDL_ReleaseGPUTexture(d,p);}};
    auto upload=transfer(FontWidth*FontHeight,SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD);
    auto* mapped=checked(SDL_MapGPUTransferBuffer(d,upload.get(),false),"map font atlas");
    std::memcpy(mapped,fontAtlas().data(),FontWidth*FontHeight); SDL_UnmapGPUTransferBuffer(d,upload.get());
    auto* cmd=checked(SDL_AcquireGPUCommandBuffer(d),"acquire font upload");
    auto* copy=SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureTransferInfo source{upload.get(),0,FontWidth,FontHeight};
    SDL_GPUTextureRegion destination{}; destination.texture=font_.get(); destination.w=FontWidth; destination.h=FontHeight; destination.d=1;
    SDL_UploadToGPUTexture(copy,&source,&destination,false); SDL_EndGPUCopyPass(copy);
    checked(SDL_SubmitGPUCommandBuffer(cmd),"upload font atlas");
}

Gpu::~Gpu() {
    if (device_) {
        SDL_WaitForGPUIdle(device_.get());
        if (inspectFence_) SDL_ReleaseGPUFence(device_.get(),inspectFence_);
        if (statsFence_) SDL_ReleaseGPUFence(device_.get(),statsFence_);
        for (auto* fence : advanceFences_) SDL_ReleaseGPUFence(device_.get(),fence);
    }
}

Resource<SDL_GPUBuffer> Gpu::buffer(unsigned size, SDL_GPUBufferUsageFlags usage) {
    SDL_GPUBufferCreateInfo info{};
    info.size = size;
    info.usage = usage;
    auto* d = device_.get();
    return {checked(SDL_CreateGPUBuffer(d, &info), "create buffer"), [d](auto* p) { SDL_ReleaseGPUBuffer(d, p); }};
}

Resource<SDL_GPUTransferBuffer> Gpu::transfer(unsigned size, SDL_GPUTransferBufferUsage usage) {
    SDL_GPUTransferBufferCreateInfo info{};
    info.size = size;
    info.usage = usage;
    auto* d = device_.get();
    return {checked(SDL_CreateGPUTransferBuffer(d, &info), "create transfer buffer"), [d](auto* p) { SDL_ReleaseGPUTransferBuffer(d, p); }};
}

Resource<SDL_GPUTexture> Gpu::texture(int width, int height, SDL_GPUTextureFormat format) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = static_cast<Uint32>(width);
    info.height = static_cast<Uint32>(height);
    info.layer_count_or_depth = info.num_levels = 1;
    auto* d = device_.get();
    return {checked(SDL_CreateGPUTexture(d, &info), "create render texture"), [d](auto* p) { SDL_ReleaseGPUTexture(d, p); }};
}

Resource<SDL_GPUShader> Gpu::shader(const char* name, SDL_GPUShaderStage stage, unsigned storage, unsigned uniforms, unsigned samplers) {
    const auto code = loadShader(name);
    SDL_GPUShaderCreateInfo info{};
    info.code = code.data(); info.code_size = code.size(); info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV; info.stage = stage;
    info.num_storage_buffers = storage; info.num_uniform_buffers = uniforms; info.num_samplers = samplers;
    auto* d = device_.get();
    return {checked(SDL_CreateGPUShader(d, &info), name), [d](auto* p) { SDL_ReleaseGPUShader(d, p); }};
}

Resource<SDL_GPUComputePipeline> Gpu::compute(const char* name, unsigned reads, unsigned writes) {
    const auto code = loadShader(name);
    SDL_GPUComputePipelineCreateInfo info{};
    info.code = code.data(); info.code_size = code.size(); info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.num_readonly_storage_buffers = reads; info.num_readwrite_storage_buffers = writes;
    info.num_uniform_buffers = 1; info.threadcount_x = 128; info.threadcount_y = info.threadcount_z = 1;
    auto* d = device_.get();
    return {checked(SDL_CreateGPUComputePipeline(d, &info), name), [d](auto* p) { SDL_ReleaseGPUComputePipeline(d, p); }};
}

Resource<SDL_GPUGraphicsPipeline> Gpu::graphics(SDL_GPUShader* vert, SDL_GPUShader* frag,
    SDL_GPUTextureFormat format, bool additive, bool ui) {
    SDL_GPUColorTargetDescription target{};
    target.format = format;
    auto& blend = target.blend_state;
    blend.enable_blend = additive || ui;
    blend.src_color_blendfactor = ui ? SDL_GPU_BLENDFACTOR_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_color_blendfactor = ui ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
    blend.color_blend_op = blend.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    blend.dst_alpha_blendfactor = ui ? SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vert; info.fragment_shader = frag;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.target_info.color_target_descriptions = &target; info.target_info.num_color_targets = 1;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    SDL_GPUVertexBufferDescription vb{};
    std::array<SDL_GPUVertexAttribute,3> attributes{};
    if (ui) {
        vb.slot = 0; vb.pitch = sizeof(UiVertex); vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        attributes[0].location = 0; attributes[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
        attributes[1].location = 1; attributes[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2; attributes[1].offset = 2 * sizeof(float);
        attributes[2].location = 2; attributes[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4; attributes[2].offset = 4 * sizeof(float);
        info.vertex_input_state.vertex_buffer_descriptions = &vb; info.vertex_input_state.num_vertex_buffers = 1;
        info.vertex_input_state.vertex_attributes = attributes.data(); info.vertex_input_state.num_vertex_attributes = 3;
    }
    auto* d = device_.get();
    return {checked(SDL_CreateGPUGraphicsPipeline(d, &info), "create graphics pipeline"),
        [d](auto* p) { SDL_ReleaseGPUGraphicsPipeline(d, p); }};
}

void Gpu::seed(const std::vector<Particle>& state, bool resetEnvironment,unsigned slotCapacity,const ResourceField* environment) {
    validateParticles(state);
    if (environment) validateResources(*environment);
    if (!resetEnvironment && ecology_ && slotCapacity==0) slotCapacity=count_;
    if (slotCapacity && (slotCapacity<state.size() || slotCapacity>MaxParticles)) throw std::invalid_argument("invalid population capacity");
    EcologyStats stats;
    if (!resetEnvironment && ecology_) stats=readEcologyStats();
    stats.alive=static_cast<unsigned>(state.size()); stats.lineages.fill(0);
    for (const auto& p : state) { ++stats.lineages[p.species]; stats.nextId=std::max(stats.nextId,p.id+1); }
    ecology_=slotCapacity!=0;
    resetEnvironment=resetEnvironment || !environmentInitialized_;
    const unsigned slots=slotCapacity ? slotCapacity : static_cast<unsigned>(state.size());
    idTable_=buffer(std::bit_ceil(slots*2u)*2*sizeof(Uint32),
        SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE);
    const auto size = slots * static_cast<unsigned>(sizeof(Particle));
    auto p0 = buffer(size, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ);
    auto p1 = buffer(size, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ);
    auto links = buffer(slots * sizeof(Uint32), SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE);
    proposals_=buffer(slots*sizeof(NeuralProposal),SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE);
    auto perception = buffer(slots * sizeof(Perception), SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE);
    auto upload = transfer(size+sizeof(ResourceField)+sizeof(EcologyStats), SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD);
    void* mapped = checked(SDL_MapGPUTransferBuffer(device_.get(), upload.get(), false), "map particle upload");
    std::memset(mapped,0,size);
    std::memcpy(mapped, state.data(), state.size()*sizeof(Particle));
    std::memcpy(static_cast<char*>(mapped)+size+sizeof(ResourceField),&stats,sizeof(stats));
    if (resetEnvironment) {
        const auto field=environment ? *environment : seedResources();
        std::memcpy(static_cast<char*>(mapped)+size,field.data(),sizeof(field));
    }
    SDL_UnmapGPUTransferBuffer(device_.get(), upload.get());
    auto* cmd = checked(SDL_AcquireGPUCommandBuffer(device_.get()), "acquire seed command buffer");
    auto* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTransferBufferLocation source{upload.get(),0};
    SDL_GPUBufferRegion destination{p0.get(),0,size};
    SDL_UploadToGPUBuffer(copy, &source, &destination, false);
    source.offset=size+sizeof(ResourceField); destination={ecologyStats_.get(),0,sizeof(EcologyStats)};
    SDL_UploadToGPUBuffer(copy,&source,&destination,false);
    if (resetEnvironment) {
        source.offset=size;
        destination={resources_.get(),0,sizeof(ResourceField)};
        SDL_UploadToGPUBuffer(copy,&source,&destination,false);
    }
    SDL_EndGPUCopyPass(copy);
    checked(SDL_SubmitGPUCommandBuffer(cmd), "submit seed");
    particles_[0] = std::move(p0); particles_[1] = std::move(p1); links_ = std::move(links);
    perception_ = std::move(perception);
    count_ = slots; current_ = 0;
    environmentInitialized_=true;
    ++generation_;
}

void Gpu::encodeTicks(SDL_GPUCommandBuffer* cmd, unsigned ticks, const Parameters& params) {
    validateParameters(params);
    if (params.ecology!=ecology_) throw std::logic_error("ecological state requires matching slot allocation");
    if (count_ == 0) throw std::logic_error("seed the simulation before advancing");
    if (params.controllers && uploadedControllers_!=params.controllers) {
        const auto bytes=static_cast<unsigned>(params.controllers->size()*sizeof(ControllerProgram));
        auto programBuffer=buffer(bytes,SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ);
        auto upload=transfer(bytes,SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD);
        auto* mapped=checked(SDL_MapGPUTransferBuffer(device_.get(),upload.get(),false),"map controller programs");
        std::memcpy(mapped,params.controllers->data(),bytes); SDL_UnmapGPUTransferBuffer(device_.get(),upload.get());
        auto* copy=SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTransferBufferLocation src{upload.get(),0}; SDL_GPUBufferRegion dst{programBuffer.get(),0,bytes};
        SDL_UploadToGPUBuffer(copy,&src,&dst,false); SDL_EndGPUCopyPass(copy);
        programs_=std::move(programBuffer); uploadedControllers_=params.controllers;
    }
    const unsigned nx = static_cast<unsigned>(WorldWidth / params.radius), ny = static_cast<unsigned>(WorldHeight / params.radius);
    const SimUniforms uniform{{count_,nx,ny,params.morphogenesis ? 1u : 0u}, {WorldWidth,WorldHeight,params.radius,TickDt},
        {params.strength,std::exp(-params.friction * TickDt),params.maxSpeed,params.repulsion}, params.attraction,
        {params.targetDensity,params.pressure,params.anisotropy,params.alignment},
        {params.diffusion,params.response,params.motility,params.signals ? 1.0f : 0.0f},
        {params.uptakeRate,params.maintenance,params.signalCost,params.motionCost},
        {params.feedRate,params.energyEnabled ? 1.0f : 0.0f,ResourceCapacity,params.plantRefuge},
        {params.contraction,params.chemotaxis,params.active ? 1.0f : 0.0f,params.ecology ? 1.0f : 0.0f},
        {params.growthRate,params.deathDelay,params.mutationRate,params.recycleYield},
        {params.decayRate,params.mineralization,0,0},
        {params.differentiation ? 1.0f : 0.0f,params.sharingRate,params.roleResponse,params.pursuit},
        {params.vegetation ? 1.0f : 0.0f,params.plantGrowth,params.plantSpread,params.growthReserve},
        {params.bondStrength,params.bendStrength,params.bondBreak,params.structure ? static_cast<float>(std::bit_ceil(count_*2u)-1) : -1.0f},
        {params.neural ? 1.0f : 0.0f,params.neuralCost,params.controllers ? static_cast<float>(params.controllers->size()) : 0.0f,
         static_cast<float>((params.blindController ? 1 : 0)|(params.noNeuralMemory ? 2 : 0)|(params.noNeuralActuation ? 4 : 0))},
        {params.propagules ? 1.0f : 0.0f,params.budding ? 1.0f : 0.0f,params.budPeriod,BudCost}};
    for (unsigned tick = 0; tick < ticks; ++tick) {
        SDL_PushGPUComputeUniformData(cmd, 0, &uniform, sizeof(uniform));
        SDL_GPUStorageBufferReadWriteBinding headBinding{heads_.get(),false,0,0,0};
        std::array<SDL_GPUStorageBufferReadWriteBinding,3> clearBindings{{headBinding,{social_.get(),false,0,0,0},{idTable_.get(),false,0,0,0}}};
        auto* pass = SDL_BeginGPUComputePass(cmd, nullptr, 0, clearBindings.data(),3);
        SDL_BindGPUComputePipeline(pass, clear_.get());
        auto cells=params.pursuit>0 ? std::max(nx*ny,ResourceCount*SpeciesCount) : nx*ny;
        if (params.structure) cells=std::max(cells,std::bit_ceil(count_*2u));
        SDL_DispatchGPUCompute(pass, (cells + 127) / 128, 1, 1);
        SDL_EndGPUComputePass(pass);

        std::array<SDL_GPUStorageBufferReadWriteBinding,4> indexBindings{{headBinding, {links_.get(),false,0,0,0},{social_.get(),false,0,0,0},{idTable_.get(),false,0,0,0}}};
        pass = SDL_BeginGPUComputePass(cmd, nullptr, 0, indexBindings.data(), 4);
        SDL_BindGPUComputePipeline(pass, index_.get());
        auto* state = particles_[current_].get();
        SDL_BindGPUComputeStorageBuffers(pass, 0, &state, 1);
        SDL_DispatchGPUCompute(pass, (count_ + 127) / 128, 1, 1);
        SDL_EndGPUComputePass(pass);

        std::array<SDL_GPUBuffer*,4> neighbours{state,heads_.get(),links_.get(),social_.get()};
        if (params.morphogenesis) {
            SDL_GPUStorageBufferReadWriteBinding senseBinding{perception_.get(),false,0,0,0};
            pass = SDL_BeginGPUComputePass(cmd,nullptr,0,&senseBinding,1);
            SDL_BindGPUComputePipeline(pass,perceive_.get());
            SDL_BindGPUComputeStorageBuffers(pass,0,neighbours.data(),4);
            SDL_DispatchGPUCompute(pass,(count_+127)/128,1,1);
            SDL_EndGPUComputePass(pass);
        }
        if (params.sharingRate>0) {
            SDL_GPUStorageBufferReadWriteBinding sharedBinding{particles_[1-current_].get(),false,0,0,0};
            pass=SDL_BeginGPUComputePass(cmd,nullptr,0,&sharedBinding,1);
            SDL_BindGPUComputePipeline(pass,transport_.get());
            std::array<SDL_GPUBuffer*,4> read{state,heads_.get(),links_.get(),perception_.get()};
            SDL_BindGPUComputeStorageBuffers(pass,0,read.data(),4);
            SDL_DispatchGPUCompute(pass,(count_+127)/128,1,1); SDL_EndGPUComputePass(pass);
            current_=1-current_; state=particles_[current_].get();
        }
        // Transport preserves positions, so the existing neighbor index and
        // geometry remain valid. Allocate food using the transported reserves.
        if (params.energyEnabled) {
            SDL_GPUStorageBufferReadWriteBinding energyBinding{resources_.get(),false,0,0,0};
            auto* energyPass=SDL_BeginGPUComputePass(cmd,nullptr,0,&energyBinding,1);
            SDL_BindGPUComputePipeline(energyPass,supply_.get());
            SDL_DispatchGPUCompute(energyPass,(ResourceCount+127)/128,1,1);
            SDL_EndGPUComputePass(energyPass);
            if (params.vegetation) {
                SDL_GPUStorageBufferReadWriteBinding plantBinding{resourcesNext_.get(),false,0,0,0};
                energyPass=SDL_BeginGPUComputePass(cmd,nullptr,0,&plantBinding,1);
                SDL_BindGPUComputePipeline(energyPass,plants_.get());
                auto* input=resources_.get(); SDL_BindGPUComputeStorageBuffers(energyPass,0,&input,1);
                SDL_DispatchGPUCompute(energyPass,(ResourceCount+127)/128,1,1); SDL_EndGPUComputePass(energyPass);
                std::swap(resources_,resourcesNext_); energyBinding.buffer=resources_.get();
            }
            energyPass=SDL_BeginGPUComputePass(cmd,nullptr,0,&energyBinding,1);
            SDL_BindGPUComputePipeline(energyPass,demand_.get());
            SDL_BindGPUComputeStorageBuffers(energyPass,0,&state,1);
            SDL_DispatchGPUCompute(energyPass,(count_+127)/128,1,1);
            SDL_EndGPUComputePass(energyPass);
            energyPass=SDL_BeginGPUComputePass(cmd,nullptr,0,&energyBinding,1);
            SDL_BindGPUComputePipeline(energyPass,allocate_.get());
            SDL_DispatchGPUCompute(energyPass,(ResourceCount+127)/128,1,1);
            SDL_EndGPUComputePass(energyPass);
        }
        if (params.neural) {
            SDL_GPUStorageBufferReadWriteBinding proposalBinding{proposals_.get(),false,0,0,0};
            auto* neuralPass=SDL_BeginGPUComputePass(cmd,nullptr,0,&proposalBinding,1);
            SDL_BindGPUComputePipeline(neuralPass,neural_.get());
            std::array<SDL_GPUBuffer*,4> inputs{state,perception_.get(),resources_.get(),programs_.get()};
            SDL_BindGPUComputeStorageBuffers(neuralPass,0,inputs.data(),4);
            SDL_DispatchGPUCompute(neuralPass,(count_+127)/128,1,1); SDL_EndGPUComputePass(neuralPass);
        }
        SDL_GPUStorageBufferReadWriteBinding outBinding{particles_[1 - current_].get(),false,0,0,0};
        pass = SDL_BeginGPUComputePass(cmd, nullptr, 0, &outBinding, 1);
        SDL_BindGPUComputePipeline(pass, simulate_.get());
        std::array<SDL_GPUBuffer*,7> read{state,heads_.get(),links_.get(),perception_.get(),resources_.get(),idTable_.get(),proposals_.get()};
        SDL_BindGPUComputeStorageBuffers(pass, 0, read.data(), static_cast<Uint32>(read.size()));
        SDL_DispatchGPUCompute(pass, (count_ + 127) / 128, 1, 1);
        SDL_EndGPUComputePass(pass);
        current_ = 1 - current_;
        if (params.ecology) {
            const SDL_GPUStorageBufferReadWriteBinding counter{ecologyStats_.get(),false,0,0,0};
            std::array<SDL_GPUStorageBufferReadWriteBinding,2> resetBindings{{{particles_[1-current_].get(),false,0,0,0},counter}};
            pass=SDL_BeginGPUComputePass(cmd,nullptr,0,resetBindings.data(),2);
            SDL_BindGPUComputePipeline(pass,ecologyReset_.get());
            SDL_DispatchGPUCompute(pass,(count_+127)/128,1,1); SDL_EndGPUComputePass(pass);
            std::array<SDL_GPUStorageBufferReadWriteBinding,3> classifyBindings{{{particles_[current_].get(),false,0,0,0},
                {resources_.get(),false,0,0,0},counter}};
            pass=SDL_BeginGPUComputePass(cmd,nullptr,0,classifyBindings.data(),3);
            SDL_BindGPUComputePipeline(pass,ecologyClassify_.get());
            SDL_DispatchGPUCompute(pass,(count_+127)/128,1,1); SDL_EndGPUComputePass(pass);
            pass=SDL_BeginGPUComputePass(cmd,nullptr,0,resetBindings.data(),2);
            SDL_BindGPUComputePipeline(pass,ecologyScatter_.get());
            auto* living=particles_[current_].get(); SDL_BindGPUComputeStorageBuffers(pass,0,&living,1);
            SDL_DispatchGPUCompute(pass,(count_+127)/128,1,1); SDL_EndGPUComputePass(pass);
            pass=SDL_BeginGPUComputePass(cmd,nullptr,0,&counter,1);
            SDL_BindGPUComputePipeline(pass,ecologyFinish_.get());
            SDL_DispatchGPUCompute(pass,1,1,1); SDL_EndGPUComputePass(pass);
            current_=1-current_;
        }
    }
}

void Gpu::advance(unsigned ticks, const Parameters& params) {
    validateParameters(params);
    if (count_ == 0) throw std::logic_error("seed the simulation before advancing");
    // Offline/warmup callers can submit much faster than the GPU executes.
    // Keep a small asynchronous window instead of retaining thousands of driver
    // command buffers/fences until the eventual state download.
    while (!advanceFences_.empty() && SDL_QueryGPUFence(device_.get(),advanceFences_.front())) {
        SDL_ReleaseGPUFence(device_.get(),advanceFences_.front()); advanceFences_.pop_front();
    }
    if (advanceFences_.size()>=16) {
        auto* fence=advanceFences_.front();
        checked(SDL_WaitForGPUFences(device_.get(),true,&fence,1),"bound offline GPU submissions");
        SDL_ReleaseGPUFence(device_.get(),fence); advanceFences_.pop_front();
    }
    auto* cmd = checked(SDL_AcquireGPUCommandBuffer(device_.get()), "acquire simulation command buffer");
    encodeTicks(cmd, ticks, params);
    advanceFences_.push_back(checked(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"submit simulation"));
}

void Gpu::resize(int width, int height, int canvasWidth, int canvasHeight) {
    if (width != width_ || height != height_ || canvasWidth != canvasWidth_ || canvasHeight != canvasHeight_) {
        auto output = texture(width, height, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
        auto density = texture(canvasWidth, canvasHeight, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT);
        output_ = std::move(output); density_ = std::move(density);
        width_ = width; height_ = height; canvasWidth_ = canvasWidth; canvasHeight_ = canvasHeight;
    }
}

void Gpu::frame(unsigned ticks, const Parameters& params, const Camera& camera, int mode,
    int width, int height, Rect canvas, const std::vector<UiVertex>& ui, bool darkMode,bool plantsVisible) {
    validateParameters(params);
    if (count_ == 0) throw std::logic_error("seed the simulation before rendering");
    if (width < 1 || height < 1 || canvas.w < 1 || canvas.h < 1) return;
    if (ui.size() * sizeof(UiVertex) > UiCapacity) throw std::runtime_error("overlay exceeds vertex capacity");
    resize(width,height,static_cast<int>(canvas.w),static_cast<int>(canvas.h));
    auto* cmd = checked(SDL_AcquireGPUCommandBuffer(device_.get()), "acquire frame command buffer");
    SDL_GPUTexture* swap = nullptr;
    Uint32 swapWidth = 0, swapHeight = 0;
    const auto waitStart=std::chrono::steady_clock::now();
    if (window_ && !SDL_WaitAndAcquireGPUSwapchainTexture(cmd, window_, &swap, &swapWidth, &swapHeight)) {
        SDL_CancelGPUCommandBuffer(cmd);
        fail("acquire swapchain");
    }
    const auto recordStart=std::chrono::steady_clock::now();
    if (!ui.empty()) {
        void* mapped = SDL_MapGPUTransferBuffer(device_.get(), uiUpload_.get(), true);
        if (!mapped) { SDL_CancelGPUCommandBuffer(cmd); fail("map overlay upload"); }
        const auto bytes = static_cast<unsigned>(ui.size() * sizeof(UiVertex));
        std::memcpy(mapped, ui.data(), bytes);
        SDL_UnmapGPUTransferBuffer(device_.get(), uiUpload_.get());
        auto* copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTransferBufferLocation src{uiUpload_.get(),0};
        SDL_GPUBufferRegion dst{uiBuffer_.get(),0,bytes};
        SDL_UploadToGPUBuffer(copy, &src, &dst, true);
        SDL_EndGPUCopyPass(copy);
    }
    encodeTicks(cmd, ticks, params);
    const auto view = cameraView(camera,canvas);
    const std::array<float,8> cameraUniform{view.x,view.y,view.width,view.height,
        mode == 1 ? 1.7f : params.morphogenesis ? 4.3f : 7.5f, static_cast<float>(mode),params.ecology ? 2.0f : params.morphogenesis ? 1.0f : 0.0f,0};
    SDL_PushGPUVertexUniformData(cmd, 0, cameraUniform.data(), sizeof(cameraUniform));
    SDL_GPUColorTargetInfo target{};
    target.texture = density_.get(); target.load_op = SDL_GPU_LOADOP_CLEAR; target.store_op = SDL_GPU_STOREOP_STORE;
    auto* pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, splat_.get());
    auto* state = particles_[current_].get();
    SDL_BindGPUVertexStorageBuffers(pass, 0, &state, 1);
    SDL_DrawGPUPrimitives(pass, 6, count_ * 9, 0, 0);
    SDL_EndGPURenderPass(pass);

    const std::array<float,12> displayUniform{canvas.w,canvas.h,static_cast<float>(mode),darkMode ? 1.0f : 0.0f,view.x,view.y,view.width,view.height,
        params.vegetation ? 1.0f : 0.0f,plantsVisible ? 1.0f : 0.0f,PlantCapacity,ResourceCapacity};
    SDL_PushGPUFragmentUniformData(cmd, 0, displayUniform.data(), sizeof(displayUniform));
    target.texture = output_.get(); target.clear_color = SDL_FColor{0.035f,0.047f,0.063f,1};
    pass = SDL_BeginGPURenderPass(cmd, &target, 1, nullptr);
    SDL_GPUViewport viewport{canvas.x,canvas.y,canvas.w,canvas.h,0,1};
    SDL_SetGPUViewport(pass, &viewport);
    SDL_BindGPUGraphicsPipeline(pass, composite_.get());
    SDL_GPUTextureSamplerBinding sample{density_.get(),sampler_.get()};
    SDL_BindGPUFragmentSamplers(pass, 0, &sample, 1);
    auto* food=resources_.get(); SDL_BindGPUFragmentStorageBuffers(pass,0,&food,1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    if (!ui.empty()) {
        viewport = {0,0,static_cast<float>(width),static_cast<float>(height),0,1};
        SDL_SetGPUViewport(pass, &viewport);
        SDL_BindGPUGraphicsPipeline(pass, overlay_.get());
        SDL_GPUTextureSamplerBinding fontBinding{font_.get(),fontSampler_.get()};
        SDL_BindGPUFragmentSamplers(pass,0,&fontBinding,1);
        SDL_GPUBufferBinding binding{uiBuffer_.get(),0};
        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        SDL_DrawGPUPrimitives(pass, static_cast<Uint32>(ui.size()), 1, 0, 0);
    }
    SDL_EndGPURenderPass(pass);
    if (swap) {
        SDL_GPUBlitInfo blit{};
        blit.source.texture = output_.get(); blit.source.w = static_cast<Uint32>(width); blit.source.h = static_cast<Uint32>(height);
        blit.destination.texture = swap; blit.destination.w = swapWidth; blit.destination.h = swapHeight;
        blit.load_op = SDL_GPU_LOADOP_DONT_CARE; blit.filter = SDL_GPU_FILTER_LINEAR;
        SDL_BlitGPUTexture(cmd, &blit);
    }
    const auto submitStart=std::chrono::steady_clock::now();
    checked(SDL_SubmitGPUCommandBuffer(cmd), "submit frame");
    const auto end=std::chrono::steady_clock::now();
    frameMetrics_={std::chrono::duration<double,std::milli>(recordStart-waitStart).count(),
        std::chrono::duration<double,std::milli>(submitStart-recordStart).count(),
        std::chrono::duration<double,std::milli>(end-submitStart).count()};
}

std::vector<Particle> Gpu::readParticles() {
    const unsigned size = count_ * sizeof(Particle);
    if (size == 0) throw std::logic_error("no particle state");
    auto download = transfer(size, SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD);
    auto* cmd = checked(SDL_AcquireGPUCommandBuffer(device_.get()), "acquire readback command buffer");
    auto* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUBufferRegion src{particles_[current_].get(),0,size};
    SDL_GPUTransferBufferLocation dst{download.get(),0};
    SDL_DownloadFromGPUBuffer(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
    auto* fence = checked(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd), "submit particle readback");
    const bool waited = SDL_WaitForGPUFences(device_.get(), true, &fence, 1);
    SDL_ReleaseGPUFence(device_.get(), fence);
    checked(waited, "wait for particle readback");
    const void* mapped = checked(SDL_MapGPUTransferBuffer(device_.get(), download.get(), false), "map particle readback");
    std::vector<Particle> result(count_);
    std::memcpy(result.data(), mapped, size);
    SDL_UnmapGPUTransferBuffer(device_.get(), download.get());
    if (ecology_) std::erase_if(result,[](const auto& p) { return p.biomass<=0; });
    return result;
}

ResourceField Gpu::readResources() {
    auto download=transfer(sizeof(ResourceField),SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD);
    auto* cmd=checked(SDL_AcquireGPUCommandBuffer(device_.get()),"acquire resource readback");
    auto* copy=SDL_BeginGPUCopyPass(cmd);
    SDL_GPUBufferRegion src{resources_.get(),0,sizeof(ResourceField)};
    SDL_GPUTransferBufferLocation dst{download.get(),0};
    SDL_DownloadFromGPUBuffer(copy,&src,&dst); SDL_EndGPUCopyPass(copy);
    auto* fence=checked(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"submit resource readback");
    const bool done=SDL_WaitForGPUFences(device_.get(),true,&fence,1);
    SDL_ReleaseGPUFence(device_.get(),fence); checked(done,"wait for resource readback");
    const void* mapped=checked(SDL_MapGPUTransferBuffer(device_.get(),download.get(),false),"map resources");
    ResourceField result; std::memcpy(result.data(),mapped,sizeof(result));
    SDL_UnmapGPUTransferBuffer(device_.get(),download.get()); return result;
}

EcologyStats Gpu::readEcologyStats() {
    auto download=transfer(sizeof(EcologyStats),SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD);
    auto* cmd=checked(SDL_AcquireGPUCommandBuffer(device_.get()),"acquire population readback");
    auto* copy=SDL_BeginGPUCopyPass(cmd);
    SDL_GPUBufferRegion src{ecologyStats_.get(),0,sizeof(EcologyStats)};
    SDL_GPUTransferBufferLocation dst{download.get(),0};
    SDL_DownloadFromGPUBuffer(copy,&src,&dst); SDL_EndGPUCopyPass(copy);
    auto* fence=checked(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"submit population readback");
    const bool done=SDL_WaitForGPUFences(device_.get(),true,&fence,1);
    SDL_ReleaseGPUFence(device_.get(),fence); checked(done,"wait for population readback");
    const void* mapped=checked(SDL_MapGPUTransferBuffer(device_.get(),download.get(),false),"map population readback");
    EcologyStats result; std::memcpy(&result,mapped,sizeof(result));
    SDL_UnmapGPUTransferBuffer(device_.get(),download.get()); return result;
}

void Gpu::requestEcologyStats() {
    if (statsFence_ || !ecology_) return;
    if (!statsDownload_) statsDownload_=transfer(sizeof(EcologyStats),SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD);
    auto* cmd=checked(SDL_AcquireGPUCommandBuffer(device_.get()),"acquire asynchronous population readback");
    auto* copy=SDL_BeginGPUCopyPass(cmd);
    SDL_GPUBufferRegion src{ecologyStats_.get(),0,sizeof(EcologyStats)};
    SDL_GPUTransferBufferLocation dst{statsDownload_.get(),0};
    SDL_DownloadFromGPUBuffer(copy,&src,&dst); SDL_EndGPUCopyPass(copy);
    statsFence_=checked(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"submit asynchronous population readback");
    statsGeneration_=generation_;
}

std::optional<EcologyStats> Gpu::pollEcologyStats() {
    if (!statsFence_ || !SDL_QueryGPUFence(device_.get(),statsFence_)) return {};
    SDL_ReleaseGPUFence(device_.get(),statsFence_); statsFence_=nullptr;
    if (statsGeneration_!=generation_) return {};
    const void* mapped=checked(SDL_MapGPUTransferBuffer(device_.get(),statsDownload_.get(),false),"map asynchronous population readback");
    EcologyStats result; std::memcpy(&result,mapped,sizeof(result));
    SDL_UnmapGPUTransferBuffer(device_.get(),statsDownload_.get()); return result;
}

void Gpu::requestInspection(std::uint64_t tick) {
    if (inspectFence_ || count_==0) return;
    const auto bytes=count_*static_cast<unsigned>(sizeof(Particle));
    if (!inspectDownload_ || bytes>inspectCapacity_) { inspectDownload_=transfer(bytes,SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD); inspectCapacity_=bytes; }
    auto* cmd=checked(SDL_AcquireGPUCommandBuffer(device_.get()),"acquire inspection command buffer");
    auto* copy=SDL_BeginGPUCopyPass(cmd);
    SDL_GPUBufferRegion src{particles_[current_].get(),0,count_*static_cast<unsigned>(sizeof(Particle))};
    SDL_GPUTransferBufferLocation dst{inspectDownload_.get(),0};
    SDL_DownloadFromGPUBuffer(copy,&src,&dst); SDL_EndGPUCopyPass(copy);
    inspectFence_=checked(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd),"submit asynchronous inspection");
    inspectCount_=count_; inspectTick_=tick; inspectGeneration_=generation_;
    inspectionDiscarded_=false;
}

std::optional<Gpu::Snapshot> Gpu::pollInspection() {
    if (!inspectFence_ || !SDL_QueryGPUFence(device_.get(),inspectFence_)) return {};
    SDL_ReleaseGPUFence(device_.get(),inspectFence_); inspectFence_=nullptr;
    if (inspectionDiscarded_ || inspectGeneration_!=generation_) return {};
    const void* mapped=checked(SDL_MapGPUTransferBuffer(device_.get(),inspectDownload_.get(),false),"map asynchronous inspection");
    Snapshot snapshot{std::vector<Particle>(inspectCount_),inspectTick_};
    std::memcpy(snapshot.particles.data(),mapped,inspectCount_*sizeof(Particle));
    SDL_UnmapGPUTransferBuffer(device_.get(),inspectDownload_.get());
    if (ecology_) std::erase_if(snapshot.particles,[](const auto& p) { return p.biomass<=0; });
    return snapshot;
}

void Gpu::capture(const std::string& path) {
    if (!output_) throw std::logic_error("render a frame before capturing");
    const unsigned size = static_cast<unsigned>(width_ * height_ * 4);
    auto download = transfer(size, SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD);
    auto* cmd = checked(SDL_AcquireGPUCommandBuffer(device_.get()), "acquire capture command buffer");
    auto* copy = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src{};
    src.texture = output_.get(); src.w = static_cast<Uint32>(width_); src.h = static_cast<Uint32>(height_); src.d = 1;
    SDL_GPUTextureTransferInfo dst{download.get(),0,static_cast<Uint32>(width_),static_cast<Uint32>(height_)};
    SDL_DownloadFromGPUTexture(copy, &src, &dst);
    SDL_EndGPUCopyPass(copy);
    auto* fence = checked(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd), "submit capture");
    const bool waited = SDL_WaitForGPUFences(device_.get(), true, &fence, 1);
    SDL_ReleaseGPUFence(device_.get(), fence);
    checked(waited, "wait for capture");
    void* mapped = checked(SDL_MapGPUTransferBuffer(device_.get(), download.get(), false), "map capture");
    SDL_Surface* surface = SDL_CreateSurfaceFrom(width_,height_,SDL_PIXELFORMAT_RGBA32,mapped,width_ * 4);
    const bool saved = surface && SDL_SaveBMP(surface, path.c_str());
    SDL_DestroySurface(surface);
    SDL_UnmapGPUTransferBuffer(device_.get(), download.get());
    checked(saved, "save capture");
}

std::string Gpu::driver() const { return SDL_GetGPUDeviceDriver(device_.get()); }
std::string Gpu::deviceName() const {
#if SDL_VERSION_ATLEAST(3,4,0)
    return SDL_GetStringProperty(SDL_GetGPUDeviceProperties(device_.get()),SDL_PROP_GPU_DEVICE_NAME_STRING,"unreported device");
#else
    return "device name unavailable with SDL < 3.4";
#endif
}
std::string Gpu::deviceDriver() const {
#if SDL_VERSION_ATLEAST(3,4,0)
    const auto properties=SDL_GetGPUDeviceProperties(device_.get());
    const std::string name=SDL_GetStringProperty(properties,SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING,"");
    const char* version=SDL_GetStringProperty(properties,SDL_PROP_GPU_DEVICE_DRIVER_INFO_STRING,nullptr);
    if (!version) version=SDL_GetStringProperty(properties,SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING,"unreported version");
    return name+" / "+version;
#else
    return "driver details unavailable with SDL < 3.4";
#endif
}
} // namespace al
