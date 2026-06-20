#include <raylib.h>
#include "game.hpp"
#include <algorithm>

int main(void) {
    const int virtualWidth = 1080;
    const int virtualHeight = 720;
    
    // Configure MSAA and VSync, then initialize window in windowed mode
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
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
            if (IsWindowFullscreen()) {
                ToggleFullscreen();
                SetWindowSize(virtualWidth, virtualHeight);
                // Center the window on the monitor
                int monitor = GetCurrentMonitor();
                SetWindowPosition(
                    (GetMonitorWidth(monitor) - virtualWidth) / 2,
                    (GetMonitorHeight(monitor) - virtualHeight) / 2
                );
            } else {
                int monitor = GetCurrentMonitor();
                int monitorWidth = GetMonitorWidth(monitor);
                int monitorHeight = GetMonitorHeight(monitor);
                SetWindowSize(monitorWidth, monitorHeight);
                ToggleFullscreen();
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
            ClearBackground(BLACK); // Black borders for pillarboxing/letterboxing
            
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
        EndDrawing();
    }
    
    // Clean up render texture
    UnloadRenderTexture(target);
    CloseWindow();
    
    return 0;
}
