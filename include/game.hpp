#pragma once
#include <raylib.h>
#include <vector>
#include "table.hpp"
#include "ball.hpp"
#include "cue.hpp"

enum GameState {
    STATE_PLAYING,
    STATE_FOUL_PLACEMENT,
    STATE_GAMEOVER
};

enum GameMode {
    MODE_8BALL,
    MODE_PRACTICE
};

class Game {
public:
    Table table;
    CueStick cue;
    std::vector<Ball> balls;
    
    GameState state;
    GameMode mode;
    
    int shots;
    int fouls;
    int pocketedCount;
    bool isVictory;
    const char* gameOverMessage;
    const char* popupMessage;
    float popupTimer; // Display text notifications for a few seconds
    
    // Audio
    Sound clackSound;
    Sound thudSound;
    Sound pocketSound;
    bool audioInitialized;
    
    // Turn tracking
    bool wasMoving;
    bool cueBallHitSomething;
    
    Camera3D camera;
    Texture2D ballTextures[16];
    Texture2D shadowTex;
    Model ballModel;
    bool modelsLoaded;
    
    Game();
    ~Game();
    
    void Init();
    void ResetGame();
    void Update(float dt);
    void Draw() const;

private:
    void Load3DAssets();
    void Unload3DAssets();
    void InitAudio();
    void CloseAudio();
    void SetupRack();
    void HandlePhysics(float dt);
    void CheckTurnEnding();
    void FireCueStick();
};
