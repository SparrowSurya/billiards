#pragma once
#include <raylib.h>
#include <algorithm>

inline Vector2 GetScaledMousePosition(bool isMainMenu = true) {
    float virtualWidth = 1080.0f;
    float virtualHeight = 720.0f;
    float screenWidth = (float)GetScreenWidth();
    float screenHeight = (float)GetScreenHeight();
    
    float scale;
    bool isFullscreen = (screenWidth > 1080.0f || screenHeight > 720.0f);
    if (isFullscreen && !isMainMenu) {
        scale = std::min(screenWidth / virtualWidth, screenHeight / 820.0f);
    } else {
        scale = std::min(screenWidth / virtualWidth, screenHeight / virtualHeight);
    }
    if (scale <= 0.0f) scale = 1.0f;
    
    Vector2 mouse = GetMousePosition();
    Vector2 virtualMouse;
    
    if (isMainMenu) {
        float offsetX = (screenWidth - virtualWidth * scale) * 0.5f;
        float offsetY = (screenHeight - virtualHeight * scale) * 0.5f;
        
        virtualMouse.x = (mouse.x - offsetX) / scale;
        virtualMouse.y = (mouse.y - offsetY) / scale;
        
        if (virtualMouse.x < 0.0f) virtualMouse.x = 0.0f;
        if (virtualMouse.x > virtualWidth) virtualMouse.x = virtualWidth;
        if (virtualMouse.y < 0.0f) virtualMouse.y = 0.0f;
        if (virtualMouse.y > virtualHeight) virtualMouse.y = virtualHeight;
    } else {
        float boardW = 1080.0f * scale;
        float boardH = 620.0f * scale;
        float headerH = 100.0f * scale;
        float offsetX = (screenWidth - boardW) * 0.5f;
        
        virtualMouse.x = (mouse.x - offsetX) / scale;
        if (virtualMouse.x < 0.0f) virtualMouse.x = 0.0f;
        if (virtualMouse.x > virtualWidth) virtualMouse.x = virtualWidth;
        
        if (mouse.y < headerH) {
            virtualMouse.y = mouse.y / scale;
            if (virtualMouse.y < 0.0f) virtualMouse.y = 0.0f;
            if (virtualMouse.y > 100.0f) virtualMouse.y = 100.0f;
        } else {
            float boardY = headerH + (screenHeight - headerH - boardH) * 0.5f;
            virtualMouse.y = 100.0f + (mouse.y - boardY) / scale;
            if (virtualMouse.y < 100.0f) virtualMouse.y = 100.0f;
            if (virtualMouse.y > virtualHeight) virtualMouse.y = virtualHeight;
        }
    }
    
    return virtualMouse;
}
