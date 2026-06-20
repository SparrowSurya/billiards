#pragma once
#include <raylib.h>
#include <vector>
#include "ball.hpp"
#include "table.hpp"

class CueStick {
private:
    Vector2 startDragPos;

public:
    float angle;           // Aiming angle in radians
    float pullDistance;    // Current pullback distance (px)
    float maxPullDistance; // Maximum pullback allowed (px)
    bool isAiming;         // True if currently charging shot
    bool isVisible;        // True if stick should be rendered

    CueStick(float maxPull = 70.0f);
    void Update(Vector2 cueBallPos, float ballRadius, bool isCueBallMoving, float dt);
    void Draw(Vector2 cueBallPos, float ballRadius) const;
    void DrawGuidelines(Vector2 cueBallPos, float ballRadius, const std::vector<Ball>& balls, const Table& table) const;
    float GetForce() const;
    bool ShouldFire() const;
    void Reset();
};
