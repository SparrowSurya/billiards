#pragma once
#include <raylib.h>
#include <algorithm>

inline Vector2 GetScaledMousePosition() {
    float virtualWidth = 1080.0f;
    float virtualHeight = 720.0f;
    float screenWidth = (float)GetScreenWidth();
    float screenHeight = (float)GetScreenHeight();
    
    float scale = std::min(screenWidth / virtualWidth, screenHeight / virtualHeight);
    if (scale <= 0.0f) scale = 1.0f;
    float offsetX = (screenWidth - virtualWidth * scale) * 0.5f;
    float offsetY = (screenHeight - virtualHeight * scale) * 0.5f;
    
    Vector2 mouse = GetMousePosition();
    Vector2 virtualMouse;
    virtualMouse.x = (mouse.x - offsetX) / scale;
    virtualMouse.y = (mouse.y - offsetY) / scale;
    
    if (virtualMouse.x < 0.0f) virtualMouse.x = 0.0f;
    if (virtualMouse.x > virtualWidth) virtualMouse.x = virtualWidth;
    if (virtualMouse.y < 0.0f) virtualMouse.y = 0.0f;
    if (virtualMouse.y > virtualHeight) virtualMouse.y = virtualHeight;
    
    return virtualMouse;
}
