#include "ball.hpp"
#include <raymath.h>
#include <cstdio>

static Color GetBallColor(int num) {
    if (num == 0) return WHITE;
    if (num == 8) return BLACK;
    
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
}

void Ball::Reset(Vector2 pos) {
    position = pos;
    velocity = Vector2Zero();
    isPocketed = false;
    pocketingAlpha = 1.0f;
    pocketingScale = 1.0f;
    targetPocket = Vector2Zero();
    isAnimatingPocket = false;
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
        }
    } else {
        // Integrate position
        position = Vector2Add(position, Vector2Scale(velocity, dt));
    }
}

void Ball::Draw() const {
    if (isPocketed) return;
    
    float currentRadius = radius * pocketingScale;
    unsigned char alpha = (unsigned char)(255 * pocketingAlpha);
    
    // 1. Shadow underneath (drawn offset bottom-right)
    Color shadowColor = Color{ 0, 0, 0, (unsigned char)(100 * pocketingAlpha) };
    Vector2 shadowOffset = Vector2Scale(Vector2{ 2.5f, 2.5f }, pocketingScale);
    DrawCircleV(Vector2Add(position, shadowOffset), currentRadius, shadowColor);
    
    // 2. Base Ball Body
    Color mainColor = color;
    mainColor.a = alpha;
    
    Color whiteColor = Color{ 255, 255, 255, alpha };
    Color blackColor = Color{ 15, 15, 15, alpha };
    Color numberBgColor = Color{ 255, 255, 255, alpha };
    Color textCol = Color{ 15, 15, 15, alpha };
    
    if (type == BallType::Cue) {
        // Cue ball: completely white/cream
        Color cueWhite = Color{ 250, 248, 240, alpha };
        DrawCircleV(position, currentRadius, cueWhite);
    } else if (type == BallType::EightBall) {
        // 8-Ball: Black with white number plate
        DrawCircleV(position, currentRadius, blackColor);
        DrawCircleV(position, currentRadius * 0.42f, numberBgColor);
        
        float fontSize = 9.0f * pocketingScale;
        DrawText("8", position.x - 3.0f * pocketingScale, position.y - 4.5f * pocketingScale, fontSize, textCol);
    } else {
        if (type == BallType::Striped) {
            // Striped: White base, then colored stripe, then white number plate
            DrawCircleV(position, currentRadius, whiteColor);
            
            // Draw colored stripe as thick line across
            Vector2 leftPoint = Vector2{ position.x - currentRadius * 0.85f, position.y };
            Vector2 rightPoint = Vector2{ position.x + currentRadius * 0.85f, position.y };
            DrawLineEx(leftPoint, rightPoint, currentRadius * 0.95f, mainColor);
        } else {
            // Solid
            DrawCircleV(position, currentRadius, mainColor);
        }
        
        // Number Bg (white plate)
        DrawCircleV(position, currentRadius * 0.42f, numberBgColor);
        
        // Draw text number
        char numStr[3];
        sprintf(numStr, "%d", number);
        float fontSize = 9.0f * pocketingScale;
        if (number >= 10) fontSize = 7.5f * pocketingScale; // Shrink font for double digits
        
        int textWidth = MeasureText(numStr, fontSize);
        DrawText(numStr, position.x - textWidth / 2.0f, position.y - fontSize / 2.0f, fontSize, textCol);
    }
    
    // 3. Glossy specular highlight (white circle overlay offset top-left)
    Color highlightColor = Color{ 255, 255, 255, (unsigned char)(110 * pocketingAlpha) };
    Vector2 highlightPos = Vector2Add(position, Vector2Scale(Vector2{ -currentRadius * 0.3f, -currentRadius * 0.3f }, 1.0f));
    DrawCircleV(highlightPos, currentRadius * 0.22f, highlightColor);
}
