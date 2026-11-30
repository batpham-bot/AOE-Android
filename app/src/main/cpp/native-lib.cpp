#include <SDL.h>

#include <algorithm>
#include <cstdint>

namespace {
constexpr int kWidth = 960;
constexpr int kHeight = 540;
constexpr int kTile = 30;
constexpr int kMapX = 30;
constexpr int kMapY = 90;
constexpr int kColumns = 30;
constexpr int kRows = 13;

struct Color {
    Uint8 r, g, b, a;
};

Color tileColor(int x, int y) {
    // Deterministic terrain pattern used only to validate SDL rendering/input.
    const std::uint32_t hash = static_cast<std::uint32_t>(
        (x * 73856093u) ^ (y * 19349663u) ^ ((x + y) * 83492791u));
    const int n = static_cast<int>(hash % 100u);
    if ((x > 21 && y < 5) || (x > 24 && y < 9)) return {48, 102, 139, 255};
    if (n < 10) return {76, 91, 48, 255};
    if (n < 19) return {116, 94, 57, 255};
    if (n < 25) return {54, 83, 46, 255};
    return {89, 119, 61, 255};
}

void fill(SDL_Renderer* renderer, int x, int y, int w, int h, Color c) {
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
    SDL_Rect rect{x, y, w, h};
    SDL_RenderFillRect(renderer, &rect);
}

void drawScene(SDL_Renderer* renderer, int selectedX, int selectedY, int taps) {
    fill(renderer, 0, 0, kWidth, kHeight, {24, 29, 27, 255});

    // Top status bar.
    fill(renderer, 0, 0, kWidth, 64, {39, 43, 36, 255});
    fill(renderer, 22, 17, 150, 30, {104, 82, 48, 255});
    fill(renderer, 190, 17, 125, 30, {63, 74, 56, 255});
    fill(renderer, 330, 17, 125, 30, {63, 74, 56, 255});
    fill(renderer, 470, 17, 125, 30, {63, 74, 56, 255});
    fill(renderer, 760, 17, 178, 30, {63, 74, 56, 255});

    // Terrain board.
    fill(renderer, 22, 82, 916, 406, {15, 19, 17, 255});
    for (int y = 0; y < kRows; ++y) {
        for (int x = 0; x < kColumns; ++x) {
            const int px = kMapX + x * kTile;
            const int py = kMapY + y * kTile;
            fill(renderer, px, py, kTile - 1, kTile - 1, tileColor(x, y));

            // A few small tree-like silhouettes as temporary map markers.
            const std::uint32_t hash = static_cast<std::uint32_t>(
                (x * 73856093u) ^ (y * 19349663u));
            if (hash % 29u == 0u) {
                fill(renderer, px + 9, py + 8, 12, 12, {42, 66, 38, 255});
                fill(renderer, px + 13, py + 18, 4, 8, {89, 65, 42, 255});
            }
        }
    }

    // Selection highlight.
    if (selectedX >= 0 && selectedY >= 0) {
        SDL_Rect selection{kMapX + selectedX * kTile, kMapY + selectedY * kTile,
                           kTile - 1, kTile - 1};
        SDL_SetRenderDrawColor(renderer, 245, 220, 139, 255);
        SDL_RenderDrawRect(renderer, &selection);
        SDL_Rect inner{selection.x + 2, selection.y + 2,
                       selection.w - 4, selection.h - 4};
        SDL_RenderDrawRect(renderer, &inner);
    }

    // Bottom command bar and touch targets.
    fill(renderer, 0, 500, kWidth, 40, {39, 43, 36, 255});
    fill(renderer, 22, 505, 150, 28, {104, 82, 48, 255});
    fill(renderer, 190, 505, 72, 28, {70, 79, 58, 255});
    fill(renderer, 272, 505, 72, 28, {70, 79, 58, 255});
    fill(renderer, 354, 505, 72, 28, {70, 79, 58, 255});
    fill(renderer, 760, 505, 178, 28, {70, 79, 58, 255});

    // Small activity indicator: changes when the user taps the map.
    const int barWidth = std::min(160, std::max(0, taps) * 8);
    fill(renderer, 770, 24, barWidth, 16, {188, 157, 91, 255});
}
} // namespace

extern "C" int SDL_main(int, char**) {
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "AOE Android - SDL2 renderer test",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        kWidth, kHeight,
        SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);

    if (!window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 2;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        SDL_Log("Accelerated renderer unavailable: %s", SDL_GetError());
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 3;
    }

    SDL_RenderSetLogicalSize(renderer, kWidth, kHeight);
    SDL_RendererInfo rendererInfo{};
    SDL_GetRendererInfo(renderer, &rendererInfo);
    SDL_Log("AOE Android SDL2 prototype started. Renderer: %s",
            rendererInfo.name ? rendererInfo.name : "unknown");

    bool running = true;
    int selectedX = -1;
    int selectedY = -1;
    int taps = 0;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_FINGERDOWN) {
                const int x = static_cast<int>(event.tfinger.x * kWidth);
                const int y = static_cast<int>(event.tfinger.y * kHeight);
                if (x >= kMapX && x < kMapX + kColumns * kTile &&
                    y >= kMapY && y < kMapY + kRows * kTile) {
                    selectedX = (x - kMapX) / kTile;
                    selectedY = (y - kMapY) / kTile;
                    ++taps;
                }
            } else if (event.type == SDL_MOUSEBUTTONDOWN) {
                const int x = event.button.x;
                const int y = event.button.y;
                if (x >= kMapX && x < kMapX + kColumns * kTile &&
                    y >= kMapY && y < kMapY + kRows * kTile) {
                    selectedX = (x - kMapX) / kTile;
                    selectedY = (y - kMapY) / kTile;
                    ++taps;
                }
            }
        }

        // Clear the complete drawable before drawing inside SDL's 16:9 logical
        // viewport. Without this, letterbox regions on taller displays can show
        // uninitialized/stale buffer contents (static noise and repeated strips).
        SDL_SetRenderDrawColor(renderer, 24, 29, 27, 255);
        SDL_RenderClear(renderer);
        drawScene(renderer, selectedX, selectedY, taps);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
