#pragma once
#include <raylib.h>
#include <vector>
#include "table.hpp"
#include "ball.hpp"
#include "cue.hpp"

enum GameState {
    STATE_MAIN_MENU,
    STATE_PLAYING,
    STATE_FOUL_PLACEMENT,
    STATE_GAME_END
};

enum GameMode {
    MODE_8BALL,
    MODE_SNOOKER,
    MODE_PRACTICE
};

enum SnookerTarget {
    TARGET_RED,
    TARGET_COLOR,
    TARGET_YELLOW_SEQ,
    TARGET_GREEN_SEQ,
    TARGET_BROWN_SEQ,
    TARGET_BLUE_SEQ,
    TARGET_PINK_SEQ,
    TARGET_BLACK_SEQ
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
    
    // Scoring and Snooker state
    int score;
    int highScore;
    int comboStreak;
    SnookerTarget snookerTarget;
    int firstContactNumber;
    
    // Audio
    Sound clackSound;
    Sound thudSound;
    Sound pocketSound;
    bool audioInitialized;
    
    // Turn tracking
    bool wasMoving;
    bool cueBallHitSomething;
    
    Camera3D camera;
    Texture2D ballTextures[23];
    Texture2D shadowTex;
    Model ballModel;
    Font mainFont;
    bool modelsLoaded;
    
    Game();
    ~Game();
    
    void Init();
    void ResetGame(GameMode selectedMode);
    void Update(float dt);
    void Draw() const;
    void DrawMainMenu() const;
    void DrawGameplay() const;
    void DrawGameEndScreen() const;
    
    // Snooker Helpers
    Vector2 GetSnookerSpot(int ballNumber) const;
    void SpotSnookerBall(Ball& b);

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
