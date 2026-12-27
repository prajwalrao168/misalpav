#include "render/gpu_grid.hpp"

int main() {

    GpuGrid gpu;

    if(!gpu.init("MisalPav", 1280, 720)) {
        return 1;
    }

    bool running = true;

    int exit_code = 0;

    while(running) {

        SDL_Event event{};
        while(SDL_PollEvent(&event)){

            if(event.type == SDL_EVENT_QUIT) {
                running = false;
            } else if(event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE){
                running = false;
            } else if (event.type == SDL_EVENT_MOUSE_WHEEL) {
                float dy = event.wheel.y;
                if (event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
                    dy = -dy;
                }
                gpu.on_scroll(dy);
            }
            
            if(!running) break;

        }

        if(!gpu.render_frame()) {
            exit_code = 1;
            break;
        }

    }

    return exit_code;
    
}