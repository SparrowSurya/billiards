#include "table.hpp"

Table::Table(float centerX, float centerY, float w, float h, float cornerPocketRad, float sidePocketRad)
    : width(w), height(h), pocketRadius(cornerPocketRad), sidePocketRadius(sidePocketRad) {
    
    left = centerX - w / 2.0f;
    right = centerX + w / 2.0f;
    top = centerY - h / 2.0f;
    bottom = centerY + h / 2.0f;
    
    // Set up pockets
    // Corner pockets are slightly offset diagonally outwards to let balls roll in properly
    float cornerOffset = 5.0f;
    float middleOffset = 9.0f;
    pockets.push_back(Pocket{ { left - cornerOffset, top - cornerOffset }, pocketRadius }); // Top-Left
    pockets.push_back(Pocket{ { centerX, top - middleOffset }, sidePocketRadius }); // Top-Middle
    pockets.push_back(Pocket{ { right + cornerOffset, top - cornerOffset }, pocketRadius }); // Top-Right
    pockets.push_back(Pocket{ { left - cornerOffset, bottom + cornerOffset }, pocketRadius }); // Bottom-Left
    pockets.push_back(Pocket{ { centerX, bottom + middleOffset }, sidePocketRadius }); // Bottom-Middle
    pockets.push_back(Pocket{ { right + cornerOffset, bottom + cornerOffset }, pocketRadius }); // Bottom-Right
    
    // Set up cushions (using the pocket gaps)
    // We start each cushion segment a bit away from the pocket centers
    float gapCorner = pocketRadius * 1.3f;
    float gapMiddle = sidePocketRadius * 0.95f;
    
    // Top Cushions
    cushions.push_back(CushionSegment{ { left + gapCorner, top }, { centerX - gapMiddle, top } });
    cushions.push_back(CushionSegment{ { centerX + gapMiddle, top }, { right - gapCorner, top } });
    
    // Bottom Cushions
    cushions.push_back(CushionSegment{ { left + gapCorner, bottom }, { centerX - gapMiddle, bottom } });
    cushions.push_back(CushionSegment{ { centerX + gapMiddle, bottom }, { right - gapCorner, bottom } });
    
    // Left Cushion
    cushions.push_back(CushionSegment{ { left, top + gapCorner }, { left, bottom - gapCorner } });
    
    // Right Cushion
    cushions.push_back(CushionSegment{ { right, top + gapCorner }, { right, bottom - gapCorner } });
}

void Table::Draw(bool drawSnookerD) const {
    // 1. Mahogany Wood Frame
    Color frameColor = Color{ 48, 24, 12, 255 };      // Mahogany dark brown
    Color frameShadow = Color{ 25, 12, 6, 255 };      // Darker edge
    Color railBorderColor = Color{ 80, 50, 30, 255 }; // Bevel border
    
    float framePadding = 26.0f;
    
    // Draw wood rails
    DrawRectangle(left - framePadding, top - framePadding, width + (framePadding * 2.0f), height + (framePadding * 2.0f), frameColor);
    DrawRectangleLines(left - framePadding, top - framePadding, width + (framePadding * 2.0f), height + (framePadding * 2.0f), frameShadow);
    
    // Draw inner rail wood border
    DrawRectangleLines(left - 1.0f, top - 1.0f, width + 2.0f, height + 2.0f, railBorderColor);
    
    // 2. Table Felt (Royal Slate Blue)
    Color feltColor = Color{ 26, 42, 64, 255 }; // Velvet indigo shade
    DrawRectangle(left, top, width, height, feltColor);
    
    // Draw Snooker D & Baulk Line visually on the felt
    if (drawSnookerD) {
        float baulkX = left + width * 0.206f;
        float centerY = (top + bottom) / 2.0f;
        float D_radius = width * (11.5f / 140.5f);
        
        Color markingColor = Color{ 255, 255, 255, 30 }; // Soft, semi-transparent white
        
        // Baulk line
        DrawLineV(Vector2{ baulkX, top }, Vector2{ baulkX, bottom }, markingColor);
        
        // D semi-circle (on the left side, from 90 to 270 degrees)
        DrawCircleSectorLines(Vector2{ baulkX, centerY }, D_radius, 90.0f, 270.0f, 32, markingColor);
    }
    
    // Draw table diamonds (sight markers) on the rails
    Color diamondColor = Color{ 210, 210, 210, 180 }; // Soft silver
    
    // Top and Bottom rails (divided into 8 sections for 7 markers, skipping pockets)
    for (int i = 1; i < 8; ++i) {
        if (i == 4) continue; // Skip middle pocket
        float x = left + width * (i / 8.0f);
        DrawCircle(x, top - (framePadding / 2.0f), 2.5f, diamondColor);
        DrawCircle(x, bottom + (framePadding / 2.0f), 2.5f, diamondColor);
    }
    
    // Left and Right rails (divided into 4 sections)
    for (int i = 1; i < 4; ++i) {
        float y = top + height * (i / 4.0f);
        DrawCircle(left - (framePadding / 2.0f), y, 2.5f, diamondColor);
        DrawCircle(right + (framePadding / 2.0f), y, 2.5f, diamondColor);
    }
    
    // 3. Cushions (drawn visually behind the collision lines)
    float centerX = (left + right) / 2.0f;
    Color cushionColor = Color{ 18, 30, 48, 255 };       // Darker slate blue for rubber body
    Color cushionHighlight = Color{ 36, 60, 96, 255 };   // Accent highlight on nose
    
    float cushionThick = 12.0f;
    float gapCorner = pocketRadius * 1.3f;
    float gapMiddle = sidePocketRadius * 0.95f;
    
    // Top Left Cushion
    DrawRectangle(left + gapCorner, top - cushionThick, centerX - gapMiddle - (left + gapCorner), cushionThick, cushionColor);
    DrawLine(left + gapCorner, top, centerX - gapMiddle, top, cushionHighlight);
    
    // Top Right Cushion
    DrawRectangle(centerX + gapMiddle, top - cushionThick, (right - gapCorner) - (centerX + gapMiddle), cushionThick, cushionColor);
    DrawLine(centerX + gapMiddle, top, right - gapCorner, top, cushionHighlight);
    
    // Bottom Left Cushion
    DrawRectangle(left + gapCorner, bottom, centerX - gapMiddle - (left + gapCorner), cushionThick, cushionColor);
    DrawLine(left + gapCorner, bottom, centerX - gapMiddle, bottom, cushionHighlight);
    
    // Bottom Right Cushion
    DrawRectangle(centerX + gapMiddle, bottom, (right - gapCorner) - (centerX + gapMiddle), cushionThick, cushionColor);
    DrawLine(centerX + gapMiddle, bottom, right - gapCorner, bottom, cushionHighlight);
    
    // Left Cushion
    DrawRectangle(left - cushionThick, top + gapCorner, cushionThick, (bottom - gapCorner) - (top + gapCorner), cushionColor);
    DrawLine(left, top + gapCorner, left, bottom - gapCorner, cushionHighlight);
    
    // Right Cushion
    DrawRectangle(right, top + gapCorner, cushionThick, (bottom - gapCorner) - (top + gapCorner), cushionColor);
    DrawLine(right, top + gapCorner, right, bottom - gapCorner, cushionHighlight);
    
    // 4. Pockets (Black interior with metallic gold borders)
    Color goldBorder = Color{ 185, 140, 50, 255 };
    Color pocketBlack = Color{ 8, 8, 12, 255 };
    
    for (const auto& pocket : pockets) {
        // Draw metallic rim
        DrawCircleV(pocket.position, pocket.radius + 3.0f, goldBorder);
        // Draw pocket hole
        DrawCircleV(pocket.position, pocket.radius, pocketBlack);
        // Inner shadow detail
        DrawCircleSector(pocket.position, pocket.radius - 2.0f, 0, 360, 8, Color{ 0, 0, 0, 100 });
    }
}
