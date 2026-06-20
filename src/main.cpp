#include <raylib.h>
#include "game.hpp"

int main(void) {
    const int screenWidth = 1080;
    const int screenHeight = 720;
    
    InitWindow(screenWidth, screenHeight, "Championship Billiards 2D");
    SetTargetFPS(60);
    
    // Create the game controller instance
    Game game;
    
    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        
        // Cap dt to prevent physics anomalies on extreme window lag/drags
        if (dt > 0.15f) dt = 0.15f;
        
        game.Update(dt);
        
        BeginDrawing();
        game.Draw();
        EndDrawing();
    }
    
    // Game destructor will close audio device and unload sounds automatically
    CloseWindow();
    
    return 0;
}
