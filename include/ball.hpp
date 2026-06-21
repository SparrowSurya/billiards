#pragma once
#include <raylib.h>

enum class BallType {
    Cue,
    Solid,
    Striped,
    EightBall
};

class Ball {
public:
    Vector2 position;
    Vector2 velocity;
    float radius;
    float mass;
    Color color;
    int number;
    BallType type;
    
    bool isPocketed;
    float pocketingAlpha;
    float pocketingScale;
    Vector2 targetPocket;
    bool isAnimatingPocket;
    bool pocketedThisTurn;
    
    Quaternion orientation;

    Ball(Vector2 pos, int num, float rad);
    void Update(float dt);
    void Draw() const;
    void StartPocketing(Vector2 pocketPos);
    void Reset(Vector2 pos);
};
