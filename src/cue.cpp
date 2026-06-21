#include "cue.hpp"
#include "app.h"
#include <raymath.h>
#include <algorithm>
#include <cmath>

CueStick::CueStick(float maxPull)
    : startDragPos(Vector2Zero()), angle(0.0f), pullDistance(0.0f), maxPullDistance(maxPull), isAiming(false), isVisible(false) {}

void CueStick::Reset() {
    pullDistance = 0.0f;
    isAiming = false;
    isVisible = false;
}

void CueStick::Update(Vector2 cueBallPos, float ballRadius, bool isCueBallMoving, float dt) {
    if (isCueBallMoving) {
        isVisible = false;
        isAiming = false;
        pullDistance = 0.0f;
        return;
    }

    Vector2 mousePos = GetScaledMousePosition(false);

    if (!isAiming) {
        isVisible = false;
        pullDistance = 0.0f;
        
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            isAiming = true;
            startDragPos = mousePos;
        }
    } else {
        Vector2 dragVec = Vector2Subtract(mousePos, startDragPos);
        float dragDist = Vector2Length(dragVec);
        
        if (dragDist > 15.0f) {
            isVisible = true;
            // Slingshot aiming: direction is opposite to the drag direction
            angle = atan2f(-dragVec.y, -dragVec.x);
            pullDistance = std::min((dragDist - 15.0f) * 0.6f, maxPullDistance);
        } else {
            // Keep stick invisible if drag distance is below small jitter threshold
            isVisible = false;
            pullDistance = 0.0f;
        }
    }
}

float CueStick::GetForce() const {
    // Return force scaled between MIN_FORCE (e.g. 150) and MAX_FORCE (e.g. 1200)
    float t = pullDistance / maxPullDistance;
    return 150.0f + t * 1050.0f;
}

bool CueStick::ShouldFire() const {
    return isAiming && isVisible && IsMouseButtonReleased(MOUSE_LEFT_BUTTON);
}

void CueStick::Draw(Vector2 cueBallPos, float ballRadius) const {
    if (!isVisible) return;

    Vector2 aimDir = Vector2{ cosf(angle), sinf(angle) };
    
    // We position the cue stick behind the cue ball based on pullback distance
    float startOffset = ballRadius + pullDistance + 7.0f;
    
    // Define the segments along the cue stick
    float shaftLength = 160.0f;
    float buttLength = 70.0f;
    
    Vector2 pTip = Vector2Subtract(cueBallPos, Vector2Scale(aimDir, startOffset));
    Vector2 pMid = Vector2Subtract(pTip, Vector2Scale(aimDir, shaftLength));
    Vector2 pButt = Vector2Subtract(pMid, Vector2Scale(aimDir, buttLength));
    
    // 1. Draw shaft (cream-colored maple wood)
    DrawLineEx(pMid, pTip, 3.2f, Color{ 245, 235, 215, 255 });
    
    // 2. Draw butt (dark mahogany walnut wood)
    DrawLineEx(pButt, pMid, 5.0f, Color{ 55, 30, 15, 255 });
    
    // 3. Draw joint ring (brass accent)
    DrawCircleV(pMid, 2.4f, Color{ 195, 155, 55, 255 });
    
    // 4. Draw white ferrule tip wrap
    Vector2 pFerruleEnd = Vector2Subtract(pTip, Vector2Scale(aimDir, -3.5f));
    DrawLineEx(pTip, pFerruleEnd, 2.4f, Color{ 240, 240, 240, 255 });
    
    // 5. Draw chalked leather tip (light cyan-blue)
    Vector2 pLeatherEnd = Vector2Subtract(pTip, Vector2Scale(aimDir, -6.0f));
    DrawLineEx(pFerruleEnd, pLeatherEnd, 2.4f, Color{ 90, 150, 210, 255 });
}

void CueStick::DrawGuidelines(Vector2 cueBallPos, float ballRadius, const std::vector<Ball>& balls, const Table& table) const {
    if (!isVisible) return;
    
    Vector2 aimDir = Vector2{ cosf(angle), sinf(angle) };
    
    // 1. Raycast Cushion Limits
    float minX = table.left + ballRadius;
    float maxX = table.right - ballRadius;
    float minY = table.top + ballRadius;
    float maxY = table.bottom - ballRadius;
    
    float tCushion = 10000.0f; // Large initial value
    
    if (aimDir.x > 0.0f) tCushion = std::min(tCushion, (maxX - cueBallPos.x) / aimDir.x);
    else if (aimDir.x < 0.0f) tCushion = std::min(tCushion, (minX - cueBallPos.x) / aimDir.x);
    
    if (aimDir.y > 0.0f) tCushion = std::min(tCushion, (maxY - cueBallPos.y) / aimDir.y);
    else if (aimDir.y < 0.0f) tCushion = std::min(tCushion, (minY - cueBallPos.y) / aimDir.y);
    
    // 2. Raycast Ball Collisions
    int closestBallIdx = -1;
    float closestBallT = tCushion;
    float targetDist = ballRadius * 2.0f;
    
    for (size_t i = 0; i < balls.size(); ++i) {
        const auto& ball = balls[i];
        if (ball.number == 0 || ball.isPocketed) continue; // Skip cue ball and pocketed ones
        
        Vector2 f = Vector2Subtract(cueBallPos, ball.position);
        float b = 2.0f * Vector2DotProduct(f, aimDir);
        float c = Vector2LengthSqr(f) - targetDist * targetDist;
        float discriminant = b * b - 4.0f * c;
        
        if (discriminant >= 0.0f) {
            float t = (-b - sqrtf(discriminant)) / 2.0f;
            if (t > 0.0f && t < closestBallT) {
                closestBallT = t;
                closestBallIdx = (int)i;
            }
        }
    }
    
    // 3. Draw Dotted Aim Line
    Vector2 ghostBallPos = Vector2Add(cueBallPos, Vector2Scale(aimDir, closestBallT));
    Vector2 delta = Vector2Subtract(ghostBallPos, cueBallPos);
    float dist = Vector2Length(delta);
    Vector2 dir = Vector2Scale(delta, 1.0f / dist);
    
    float step = 8.0f;
    for (float s = 10.0f; s < dist; s += step * 2.0f) {
        float len = std::min(step, dist - s);
        Vector2 p1 = Vector2Add(cueBallPos, Vector2Scale(dir, s));
        Vector2 p2 = Vector2Add(cueBallPos, Vector2Scale(dir, s + len));
        DrawLineV(p1, p2, Color{ 255, 255, 255, 120 });
    }
    
    // 4. Draw Ghost Ball and Separation Vectors
    if (closestBallIdx != -1) {
        // Draw transparent ghost ball outline at hit position
        DrawCircleLinesV(ghostBallPos, ballRadius, Color{ 255, 255, 255, 130 });
        DrawCircleV(ghostBallPos, ballRadius, Color{ 255, 255, 255, 25 });
        
        const auto& targetBall = balls[closestBallIdx];
        
        // Target path is along the normal (from ghost center to target center)
        Vector2 normal = Vector2Normalize(Vector2Subtract(targetBall.position, ghostBallPos));
        Vector2 targetExitEnd = Vector2Add(targetBall.position, Vector2Scale(normal, 35.0f));
        
        // Draw target path line (gold color)
        DrawLineEx(targetBall.position, targetExitEnd, 1.8f, Color{ 235, 195, 30, 160 });
        DrawCircleV(targetExitEnd, 2.0f, Color{ 235, 195, 30, 160 });
        
        // Cue exit path is perpendicular to the normal (tangent component of aimDir)
        float dot = Vector2DotProduct(aimDir, normal);
        Vector2 cueExitDir = Vector2Subtract(aimDir, Vector2Scale(normal, dot));
        if (Vector2LengthSqr(cueExitDir) > 0.0f) {
            cueExitDir = Vector2Normalize(cueExitDir);
            Vector2 cueExitEnd = Vector2Add(ghostBallPos, Vector2Scale(cueExitDir, 35.0f));
            
            // Draw cue path line (white)
            DrawLineEx(ghostBallPos, cueExitEnd, 1.8f, Color{ 255, 255, 255, 160 });
            DrawCircleV(cueExitEnd, 2.0f, Color{ 255, 255, 255, 160 });
        }
    } else {
        // Reflected cushion bounce indicator
        Vector2 reflectDir = aimDir;
        if (std::abs(ghostBallPos.x - minX) < 1.0f || std::abs(ghostBallPos.x - maxX) < 1.0f) {
            reflectDir.x = -reflectDir.x;
        }
        if (std::abs(ghostBallPos.y - minY) < 1.0f || std::abs(ghostBallPos.y - maxY) < 1.0f) {
            reflectDir.y = -reflectDir.y;
        }
        reflectDir = Vector2Normalize(reflectDir);
        Vector2 reflectEnd = Vector2Add(ghostBallPos, Vector2Scale(reflectDir, 35.0f));
        
        DrawCircleLinesV(ghostBallPos, 3.0f, Color{ 255, 255, 255, 150 });
        DrawLineEx(ghostBallPos, reflectEnd, 1.8f, Color{ 255, 255, 255, 130 });
    }
}
