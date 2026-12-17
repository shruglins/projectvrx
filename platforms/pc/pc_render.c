/* SDL2 present glue (S3a, D-S3-2/D-S3-7): window + scaled blit of the
 * fixed 640x480 internal framebuffer (D-S3-4). _WIN32 only; the Linux
 * cross-build of the vrx exe keeps the terminal driver and never calls
 * these (D-S3-7).
 *
 * Input is NOT routed through SDL: main.c keeps the S2e-a
 * GetAsyncKeyState driver (exact held semantics, D-S3-2). */

#ifdef _WIN32

#include "pc_render.h"

#include <stdio.h>

#include <SDL2/SDL.h>

#define VRX_WINDOW_SCALE 2 /* 1280x960 window for the 640x480 grid */

static SDL_Window *g_window;
static SDL_Renderer *g_renderer;
static SDL_Texture *g_texture;

int pc_render_init(void)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "pc_render: SDL_Init failed: %s\n", SDL_GetError());
        return -1;
    }

    g_window = SDL_CreateWindow(
        "Project VRX (S3a renderer foundation)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        VRX_RENDER_WIDTH * VRX_WINDOW_SCALE,
        VRX_RENDER_HEIGHT * VRX_WINDOW_SCALE,
        SDL_WINDOW_SHOWN);
    if (g_window == NULL) {
        fprintf(stderr, "pc_render: SDL_CreateWindow failed: %s\n", SDL_GetError());
        return -1;
    }

    g_renderer = SDL_CreateRenderer(g_window, -1,
                                    SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (g_renderer == NULL) {
        fprintf(stderr, "pc_render: SDL_CreateRenderer failed: %s\n", SDL_GetError());
        return -1;
    }

    g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGB888,
                                  SDL_TEXTUREACCESS_STREAMING,
                                  VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT);
    if (g_texture == NULL) {
        fprintf(stderr, "pc_render: SDL_CreateTexture failed: %s\n", SDL_GetError());
        return -1;
    }

    return 0;
}

int pc_render_poll_quit(void)
{
    SDL_Event ev;
    while (SDL_PollEvent(&ev) != 0) {
        if (ev.type == SDL_QUIT) {
            return 1;
        }
    }
    return 0;
}

void pc_render_present(const uint8_t *framebuffer_rgb)
{
    /* Upload the internal framebuffer and stretch it to the window
     * (SDL_RenderCopy scales to the full renderer target). */
    if (SDL_UpdateTexture(g_texture, NULL, framebuffer_rgb,
                          (int)(VRX_RENDER_WIDTH * VRX_RENDER_BYTES_PER_PIXEL)) != 0) {
        return;
    }
    SDL_RenderClear(g_renderer);
    SDL_RenderCopy(g_renderer, g_texture, NULL, NULL);
    SDL_RenderPresent(g_renderer);
}

void pc_render_shutdown(void)
{
    if (g_texture != NULL) {
        SDL_DestroyTexture(g_texture);
    }
    if (g_renderer != NULL) {
        SDL_DestroyRenderer(g_renderer);
    }
    if (g_window != NULL) {
        SDL_DestroyWindow(g_window);
    }
    g_texture = NULL;
    g_renderer = NULL;
    g_window = NULL;
    SDL_Quit();
}

#endif /* _WIN32 */