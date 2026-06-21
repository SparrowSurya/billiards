#pragma once
#include <raylib.h>
#include <vector>

struct CushionSegment {
    Vector2 p1;
    Vector2 p2;
};

struct Pocket {
    Vector2 position;
    float radius;
};

class Table {
public:
    float left;
    float right;
    float top;
    float bottom;
    float width;
    float height;
    float pocketRadius;
    
    std::vector<CushionSegment> cushions;
    std::vector<Pocket> pockets;

    Table(float centerX, float centerY, float w, float h, float pocketRad);
    void Draw(bool drawSnookerD = false) const;
};
