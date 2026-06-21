#include <raylib.h>
#include "game.hpp"
#include <algorithm>

int main(void) {
    const int virtualWidth = 1080;
    const int virtualHeight = 720;
    
    // Configure MSAA, VSync, and High-DPI, then initialize window in windowed mode
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);
    InitWindow(virtualWidth, virtualHeight, "Championship Billiards");
    SetTargetFPS(60);
    
    // Create render texture target for virtual resolution scaling
    RenderTexture2D target = LoadRenderTexture(virtualWidth, virtualHeight);
    SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
    
    // Create the game controller instance
    Game game;
    
    while (!WindowShouldClose()) {
        // Toggle fullscreen using F5 key with aspect ratio preservation
        if (IsKeyPressed(KEY_F5)) {
            static bool isBorderless = false;
            isBorderless = !isBorderless;
            ToggleBorderlessWindowed();
            if (!isBorderless) {
                SetWindowSize(virtualWidth, virtualHeight);
                // Center the window on the monitor using logical coordinate matching
                int monitor = GetCurrentMonitor();
                Vector2 dpi = GetWindowScaleDPI();
                float dpiScaleX = (dpi.x > 0.0f) ? dpi.x : 1.0f;
                float dpiScaleY = (dpi.y > 0.0f) ? dpi.y : 1.0f;
                int monitorWidthLogical = (int)((float)GetMonitorWidth(monitor) / dpiScaleX);
                int monitorHeightLogical = (int)((float)GetMonitorHeight(monitor) / dpiScaleY);
                SetWindowPosition(
                    (monitorWidthLogical - virtualWidth) / 2,
                    (monitorHeightLogical - virtualHeight) / 2
                );
            }
        }
        
        float dt = GetFrameTime();
        
        // Cap dt to prevent physics anomalies on extreme window lag/drags
        if (dt > 0.15f) dt = 0.15f;
        
        game.Update(dt);
        
        // Render everything to the virtual resolution texture target
        BeginTextureMode(target);
            game.Draw();
        EndTextureMode();
        
        // Draw the virtual resolution texture target centered on the fullscreen window
        BeginDrawing();
            if (game.state == STATE_MAIN_MENU) {
                ClearBackground(BLACK); // Black borders for main menu letterboxing/pillarboxing
                
                float scale = std::min((float)GetScreenWidth() / virtualWidth, (float)GetScreenHeight() / virtualHeight);
                
                Rectangle destRec = {
                    (GetScreenWidth() - ((float)virtualWidth * scale)) * 0.5f,
                    (GetScreenHeight() - ((float)virtualHeight * scale)) * 0.5f,
                    (float)virtualWidth * scale,
                    (float)virtualHeight * scale
                };
                
                // OpenGL textures are Y-flipped relative to screen coords, so we flip target height
                Rectangle sourceRec = { 0.0f, 0.0f, (float)target.texture.width, -(float)target.texture.height };
                
                DrawTexturePro(target.texture, sourceRec, destRec, Vector2{ 0, 0 }, 0.0f, WHITE);
            } else {
                // Clear screen with the dark background slate color to avoid harsh black borders in gameplay
                ClearBackground(Color{ 10, 15, 22, 255 });
                
                float scale;
                bool isFullscreen = (GetScreenWidth() > virtualWidth || GetScreenHeight() > virtualHeight);
                if (isFullscreen) {
                    scale = std::min((float)GetScreenWidth() / virtualWidth, (float)GetScreenHeight() / 820.0f);
                } else {
                    scale = std::min((float)GetScreenWidth() / virtualWidth, (float)GetScreenHeight() / virtualHeight);
                }
                if (scale <= 0.0f) scale = 1.0f;
                
                float headerHeightOnScreen = 100.0f * scale;
                float boardH = 620.0f * scale;
                float boardY = headerHeightOnScreen + (GetScreenHeight() - headerHeightOnScreen - boardH) * 0.5f;
                
                float headerWidthOnScreen = 1080.0f * scale;
                float headerX = (GetScreenWidth() - headerWidthOnScreen) * 0.5f;
                
                // Draw header background spanning the whole screen width (no letterbox bars above the header)
                DrawRectangle(0, 0, GetScreenWidth(), (int)headerHeightOnScreen, Color{ 14, 22, 34, 255 });
                DrawLine(0, (int)headerHeightOnScreen, GetScreenWidth(), (int)headerHeightOnScreen, Color{ 36, 60, 96, 255 });
                
                // Draw header texture content (top 100px of virtual screen) centered
                // Texture is Y-flipped, so top 100px of texture is Y = 620.0f to 720.0f, height is -100.0f
                Rectangle headerSource = { 0.0f, 620.0f, 1080.0f, -100.0f };
                Rectangle headerDest = { headerX, 0.0f, headerWidthOnScreen, headerHeightOnScreen };
                DrawTexturePro(target.texture, headerSource, headerDest, Vector2{ 0, 0 }, 0.0f, WHITE);
                
                // Draw board centered in the remaining space below the header
                float boardX = (GetScreenWidth() - headerWidthOnScreen) * 0.5f;
                
                // Texture is Y-flipped, so board (bottom 620px of virtual screen) is Y = 0.0f to 620.0f, height is -620.0f
                Rectangle boardSource = { 0.0f, 0.0f, 1080.0f, -620.0f };
                Rectangle boardDest = { boardX, boardY, headerWidthOnScreen, boardH };
                DrawTexturePro(target.texture, boardSource, boardDest, Vector2{ 0, 0 }, 0.0f, WHITE);
            }
        EndDrawing();
    }
    
    // Clean up render texture
    UnloadRenderTexture(target);
    CloseWindow();
    
    return 0;
}
