#include "ball.hpp"
#include <raymath.h>
#include <cstdio>

static Color GetBallColor(int num) {
    if (num == 0) return WHITE;
    if (num == 8) return BLACK;
    if (num == 16) return Color{ 210, 35, 40, 255 };  // Snooker Red
    if (num == 17) return Color{ 235, 195, 30, 255 };  // Snooker Yellow
    if (num == 18) return Color{ 20, 115, 60, 255 };   // Snooker Green
    if (num == 19) return Color{ 120, 75, 45, 255 };   // Snooker Brown
    if (num == 20) return Color{ 25, 75, 160, 255 };   // Snooker Blue
    if (num == 21) return Color{ 235, 120, 160, 255 }; // Snooker Pink
    if (num == 22) return Color{ 15, 15, 15, 255 };    // Snooker Black
    
    switch (num % 8) {
        case 1: return Color{ 235, 195, 30, 255 };  // Yellow
        case 2: return Color{ 25, 75, 160, 255 };   // Blue
        case 3: return Color{ 210, 35, 40, 255 };   // Red
        case 4: return Color{ 95, 45, 140, 255 };   // Purple
        case 5: return Color{ 235, 110, 30, 255 };  // Orange
        case 6: return Color{ 20, 115, 60, 255 };   // Green
        case 7: return Color{ 120, 35, 35, 255 };   // Maroon/Brown
        default: return WHITE;
    }
}


Ball::Ball(Vector2 pos, int num, float rad)
    : position(pos), velocity(Vector2Zero()), radius(rad), mass(1.0f), number(num) {
    
    color = GetBallColor(num);
    
    if (num == 0) {
        type = BallType::Cue;
    } else if (num == 8) {
        type = BallType::EightBall;
    } else if (num > 8) {
        type = BallType::Striped;
    } else {
        type = BallType::Solid;
    }
    
    isPocketed = false;
    pocketingAlpha = 1.0f;
    pocketingScale = 1.0f;
    targetPocket = Vector2Zero();
    isAnimatingPocket = false;
    pocketedThisTurn = false;
    orientation = QuaternionIdentity();
}

void Ball::Reset(Vector2 pos) {
    position = pos;
    velocity = Vector2Zero();
    isPocketed = false;
    pocketingAlpha = 1.0f;
    pocketingScale = 1.0f;
    targetPocket = Vector2Zero();
    isAnimatingPocket = false;
    pocketedThisTurn = false;
    orientation = QuaternionIdentity();
}

void Ball::StartPocketing(Vector2 pocketPos) {
    isAnimatingPocket = true;
    targetPocket = pocketPos;
    velocity = Vector2Zero(); // Stop physics movement
}

void Ball::Update(float dt) {
    if (isPocketed) return;
    
    if (isAnimatingPocket) {
        // Slide slowly towards the pocket center
        position = Vector2Lerp(position, targetPocket, 10.0f * dt);
        
        // Scale and fade
        pocketingScale -= 3.0f * dt;
        pocketingAlpha -= 3.0f * dt;
        
        if (pocketingScale <= 0.0f || pocketingAlpha <= 0.0f) {
            pocketingScale = 0.0f;
            pocketingAlpha = 0.0f;
            isPocketed = true;
            isAnimatingPocket = false;
            pocketedThisTurn = true;
        }
    } else {
        // Integrate position
        position = Vector2Add(position, Vector2Scale(velocity, dt));
        
        // Accumulate rolling rotation in 3D space
        float speed = Vector2Length(velocity);
        if (speed > 0.0f) {
            Vector3 rotAxis = Vector3Normalize(Vector3{ velocity.y, 0.0f, -velocity.x });
            float angleChange = (speed * dt) / radius;
            Quaternion deltaRot = QuaternionFromAxisAngle(rotAxis, angleChange);
            orientation = QuaternionMultiply(deltaRot, orientation);
        }
    }
}

void Ball::Draw() const {
    // Left empty: rendering is handled inside Game::Draw using 3D meshes
}
