#include "gpu_grid.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <cstring>
#include <vector>

constexpr Uint32 kCardCount = 60;
constexpr float kCardWidth = 180.0f;
constexpr float kCardHeight = 220.0f;
constexpr float kGap = 16.0f;
constexpr float kMargin = 20.0f;
constexpr float kScrollStep = 60.0f;

GpuGrid::~GpuGrid() {

    if(device != nullptr) {
        if(!SDL_WaitForGPUIdle(device)){
            std::cerr<<"SDL_WaitForGPUIdle error: "<<SDL_GetError()<<"\n";
        }
    }

    if (card_buffer != nullptr && device != nullptr) {
        SDL_ReleaseGPUBuffer(device, card_buffer);
    }

    if(pipeline != nullptr && device != nullptr) {
        SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
    }

    if(window_claimed && device != nullptr && window != nullptr) {
        SDL_ReleaseWindowFromGPUDevice(device, window);
    }

    if(device != nullptr) {
        SDL_DestroyGPUDevice(device);
    }

    if(window != nullptr) {
        SDL_DestroyWindow(window);
    }

    if(sdl_initialized) {
        SDL_Quit();
    }

}

static int compute_cols(Uint32 viewport_width) {
    const float usable_w = static_cast<float>(viewport_width) - 2.0f * kMargin;
    const int raw_cols = static_cast<int>(std::floor((usable_w + kGap) / (kCardWidth + kGap)));
    return std::max(1, raw_cols);
}

static float compute_content_height(Uint32 count, int cols) {
    if (count == 0) {
        return 2.0f * kMargin;
    }
    const Uint32 ucols = static_cast<Uint32>(std::max(1, cols));
    const Uint32 rows = (count + ucols - 1) / ucols;
    return 2.0f * kMargin + static_cast<float>(rows) * kCardHeight + static_cast<float>(rows - 1) * kGap;
}

static float clamp_scroll_value(float value, Uint32 count, int cols, float viewport_height) {
    if (cols <= 0 || viewport_height <= 0.0f) {
        return 0.0f;
    }
    const float content_height = compute_content_height(count, cols);
    const float max_scroll = std::max(0.0f, content_height - viewport_height);
    return std::clamp(value, 0.0f, max_scroll);
}

static SDL_GPUShader* load_shader(SDL_GPUDevice* device, const char* path, SDL_GPUShaderStage stage, Uint32 num_storage_buffers, Uint32 num_uniform_buffers) {

    size_t code_size = 0;
    void* code = SDL_LoadFile(path, &code_size);

    if (code == nullptr) {
        std::cerr << "SDL_LoadFile failed (" << path << "): " << SDL_GetError() << "\n";
        return nullptr;
    }

    SDL_GPUShaderCreateInfo info{};
    info.code_size = code_size;
    info.code = static_cast<const Uint8*>(code);
    info.entrypoint = "main";
    info.format = SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = stage;
    info.num_storage_buffers = num_storage_buffers;
    info.num_uniform_buffers = num_uniform_buffers;

    SDL_GPUShader *shader = SDL_CreateGPUShader(device, &info);
    SDL_free(code);

    if(shader == nullptr) {
        std::cerr << "SDL_CreateGPUShader failed (" << path << "): " << SDL_GetError() << "\n";
    }

    return shader;

}

bool GpuGrid::init(const char* title, int width, int height) {

    if(!SDL_Init(SDL_INIT_VIDEO)){
        std::cerr<<"SDL_Init failed: "<<SDL_GetError()<<"\n";
        return false;
    }

    sdl_initialized = true;

    window = SDL_CreateWindow(title, width, height, SDL_WINDOW_RESIZABLE);

    if(window == nullptr) {
        std::cerr<<"SDL_CreateWindow failed: "<<SDL_GetError()<<"\n";
        return false;
    }

#ifdef NDEBUG
    constexpr bool gpu_debug = false;
#else
    constexpr bool gpu_debug = true;
#endif

    device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, gpu_debug, nullptr);

    if(device == nullptr) {
        std::cerr<<"SDL_CreateGPUDevice failed: "<<SDL_GetError() << "\n";
        return false;
    }

    const char* driver = SDL_GetGPUDeviceDriver(device);

    std::cout<<"Device driver:- "<<(driver != nullptr ? driver : "none")<<"\n";

    if(!SDL_ClaimWindowForGPUDevice(device, window)) {
        std::cerr<<"SDL_ClaimWindowForGPUDevice failed: "<<SDL_GetError() << "\n";
        return false;
    }

    window_claimed = true;

    SDL_GPUShader *vert_shader = load_shader(device, "build/debug/card.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX, 1, 1);

    if(vert_shader == nullptr) {
        std::cerr<<"load_shader() failed for vertex: "<<SDL_GetError()<<"\n";
        return false;
    }

    SDL_GPUShader *frag_shader = load_shader(device,"build/debug/card.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);

    if(frag_shader == nullptr) {
        std::cerr<<"load_shader() failed for fragment: "<<SDL_GetError()<<"\n";
        SDL_ReleaseGPUShader(device, vert_shader);
        return false;
    }

    SDL_GPUColorTargetDescription color_desc{};
    color_desc.format = SDL_GetGPUSwapchainTextureFormat(device, window);

    SDL_GPUGraphicsPipelineCreateInfo pipeline_info{};
    pipeline_info.vertex_shader = vert_shader;
    pipeline_info.fragment_shader = frag_shader;
    pipeline_info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pipeline_info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pipeline_info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pipeline_info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    pipeline_info.target_info.color_target_descriptions = &color_desc;
    pipeline_info.target_info.num_color_targets = 1;

    pipeline = SDL_CreateGPUGraphicsPipeline(device, &pipeline_info);

    SDL_ReleaseGPUShader(device, vert_shader);
    SDL_ReleaseGPUShader(device, frag_shader);

    if (pipeline == nullptr) {
        std::cerr << "SDL_CreateGPUGraphicsPipeline failed: " << SDL_GetError() << "\n";
        return false;
    }

    card_count = kCardCount;
    const Uint32 buffer_size = card_count * static_cast<Uint32>(sizeof(CardInstance));

    SDL_GPUBufferCreateInfo buffer_info{};
    buffer_info.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
    buffer_info.size = buffer_size;

    card_buffer = SDL_CreateGPUBuffer(device, &buffer_info);
    if (card_buffer == nullptr) {
        std::cerr << "SDL_CreateGPUBuffer failed: " << SDL_GetError() << "\n";
        return false;
    }

    return true;
}

void GpuGrid::on_scroll(float wheel_y) {
    scroll_y = clamp_scroll_value(scroll_y - wheel_y * kScrollStep, card_count, current_cols, last_viewport_height);
}

bool GpuGrid::upload_cards(SDL_GPUCommandBuffer* cmdbuf, int cols) {
    std::vector<CardInstance> cards;
    cards.reserve(card_count);

    const Uint32 ucols = static_cast<Uint32>(cols);
    for (Uint32 i = 0; i < card_count; ++i) {
        const Uint32 row = i / ucols;
        const Uint32 col = i % ucols;

        CardInstance card{};
        card.x = kMargin + static_cast<float>(col) * (kCardWidth + kGap);
        card.y = kMargin + static_cast<float>(row) * (kCardHeight + kGap);
        card.width = kCardWidth;
        card.height = kCardHeight;

        const float t = static_cast<float>(i) / static_cast<float>(card_count > 1u ? card_count - 1u : 1u);
        card.r = 0.10f + 0.35f * (static_cast<float>(i % 4u) / 3.0f);
        card.g = 0.25f + 0.65f * t;
        card.b = 0.95f - 0.40f * t;
        card.a = 1.0f;
        cards.push_back(card);
    }

    const Uint32 buffer_size = static_cast<Uint32>(cards.size() * sizeof(CardInstance));

    SDL_GPUTransferBufferCreateInfo transfer_info{};
    transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    transfer_info.size = buffer_size;

    SDL_GPUTransferBuffer* transfer_buffer = SDL_CreateGPUTransferBuffer(device, &transfer_info);
    if (transfer_buffer == nullptr) {
        std::cerr << "SDL_CreateGPUTransferBuffer failed: " << SDL_GetError() << "\n";
        return false;
    }

    void* mapped = SDL_MapGPUTransferBuffer(device, transfer_buffer, false);
    if (mapped == nullptr) {
        std::cerr << "SDL_MapGPUTransferBuffer failed: " << SDL_GetError() << "\n";
        SDL_ReleaseGPUTransferBuffer(device, transfer_buffer);
        return false;
    }

    std::memcpy(mapped, cards.data(), buffer_size);
    SDL_UnmapGPUTransferBuffer(device, transfer_buffer);

    SDL_GPUCopyPass* copy_pass = SDL_BeginGPUCopyPass(cmdbuf);
    if (copy_pass == nullptr) {
        std::cerr << "SDL_BeginGPUCopyPass failed: " << SDL_GetError() << "\n";
        SDL_ReleaseGPUTransferBuffer(device, transfer_buffer);
        return false;
    }

    SDL_GPUTransferBufferLocation source{};
    source.transfer_buffer = transfer_buffer;
    source.offset = 0;

    SDL_GPUBufferRegion destination{};
    destination.buffer = card_buffer;
    destination.offset = 0;
    destination.size = buffer_size;

    SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
    SDL_EndGPUCopyPass(copy_pass);
    SDL_ReleaseGPUTransferBuffer(device, transfer_buffer);

    current_cols = cols;
    return true;
}

bool GpuGrid::render_frame() {

    SDL_GPUCommandBuffer *cmdbuf = SDL_AcquireGPUCommandBuffer(device);

    if(cmdbuf == nullptr) {
        std::cerr<<"SDL_AcquireGPUCommandBuffer failed: "<<SDL_GetError() << "\n";
        return false;
    }

    SDL_GPUTexture *swapchain_texture = nullptr;
    Uint32 swapchain_width =0, swapchain_height = 0;

    const bool acquired = SDL_WaitAndAcquireGPUSwapchainTexture(cmdbuf, window, &swapchain_texture, &swapchain_width, &swapchain_height);

    if(!acquired) {
        std::cerr << "SDL_WaitAndAcquireGPUSwapchainTexture failed: " << SDL_GetError() << '\n';
    }



    else if (swapchain_texture != nullptr && swapchain_height > 0 && swapchain_width > 0) {
        last_viewport_height = static_cast<float>(swapchain_height);

        const int cols = compute_cols(swapchain_width);
        if (cols != current_cols) {
            if (!upload_cards(cmdbuf, cols)) {
                SDL_CancelGPUCommandBuffer(cmdbuf);
                return false;
            }
        }

        scroll_y = clamp_scroll_value(scroll_y, card_count, current_cols, last_viewport_height);

        ViewParams view{};
        view.viewport_width = static_cast<float>(swapchain_width);
        view.viewport_height = static_cast<float>(swapchain_height);
        view.scroll_y = scroll_y;
        view.pad = 0.0f;
        SDL_PushGPUVertexUniformData(cmdbuf, 0, &view, static_cast<Uint32>(sizeof(view)));

        SDL_GPUColorTargetInfo colour_target{};
        colour_target.texture = swapchain_texture;
        colour_target.clear_color = SDL_FColor{0.80f, 0.19f, 0.26f, 1.0f};
        colour_target.load_op = SDL_GPU_LOADOP_CLEAR;
        colour_target.store_op = SDL_GPU_STOREOP_STORE;

        SDL_GPURenderPass* render_pass = SDL_BeginGPURenderPass(cmdbuf, &colour_target, 1, nullptr);

        if (render_pass != nullptr) {
            SDL_BindGPUGraphicsPipeline(render_pass, pipeline);
            SDL_BindGPUVertexStorageBuffers(render_pass, 0, &card_buffer, 1);
            SDL_DrawGPUPrimitives(render_pass, 6, card_count, 0, 0);
            SDL_EndGPURenderPass(render_pass);
        } else {
            std::cerr << "SDL_BeginGPURenderPass failed: " << SDL_GetError() << '\n';
        }
    }

    if(!SDL_SubmitGPUCommandBuffer(cmdbuf)) {
        std::cerr << "SDL_SubmitGPUCommandBuffer failed: " << SDL_GetError() << '\n';
        return false;
    }

    return true;

}  