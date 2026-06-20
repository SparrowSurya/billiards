#pragma once
#include <raylib.h>

namespace Physics {
    // Find the closest point on the segment p1 -> p2 to the given center
    Vector2 ClosestPointOnSegment(Vector2 center, Vector2 p1, Vector2 p2);

    // Resolve collision and overlap between two balls
    void ResolveBallCollision(Vector2& posA, Vector2& velA, float massA,
                              Vector2& posB, Vector2& velB, float massB,
                              float radius, float elasticity);
}
