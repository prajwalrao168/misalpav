#pragma once
#include <SDL3/SDL.h>

struct CardInstance {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;
};

static_assert(sizeof(CardInstance) == 32);

struct ViewParams {
    float viewport_width = 0.0f;
    float viewport_height = 0.0f;
    float scroll_y = 0.0f;
    float pad = 0.0f;
};

static_assert(sizeof(ViewParams) == 16);

class GpuGrid {

public:

    GpuGrid() = default;
    ~GpuGrid();
    GpuGrid& operator=(const GpuGrid&) = delete;
    GpuGrid(const GpuGrid&) = delete;

    bool init(const char* title, int width, int height);
    bool render_frame();
    void on_scroll(float wheel_y);

private:

    Uint32 card_count = 12;

    float scroll_y = 0.0f;
    float last_viewport_height = 0.0f;

    bool sdl_initialized = false;
    bool window_claimed = false;

    SDL_Window* window = nullptr;
    SDL_GPUDevice* device = nullptr;
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    SDL_GPUBuffer* card_buffer = nullptr;
    int current_cols = 0;

    bool upload_cards(SDL_GPUCommandBuffer* cmdbuf, int cols);
    
};