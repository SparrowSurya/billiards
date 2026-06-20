#include "physics.hpp"
#include <raymath.h>
#include <algorithm>

Vector2 Physics::ClosestPointOnSegment(Vector2 center, Vector2 p1, Vector2 p2) {
    Vector2 ab = Vector2Subtract(p2, p1);
    Vector2 ac = Vector2Subtract(center, p1);
    
    float abLenSq = Vector2LengthSqr(ab);
    if (abLenSq == 0.0f) return p1;
    
    // Project ac onto ab, clamping to segment limits [0, 1]
    float t = Vector2DotProduct(ac, ab) / abLenSq;
    t = std::max(0.0f, std::min(1.0f, t));
    
    return Vector2Add(p1, Vector2Scale(ab, t));
}

void Physics::ResolveBallCollision(Vector2& posA, Vector2& velA, float massA,
                                  Vector2& posB, Vector2& velB, float massB,
                                  float radius, float elasticity) {
    Vector2 delta = Vector2Subtract(posB, posA);
    float dist = Vector2Length(delta);
    float minDist = radius * 2.0f;
    
    if (dist >= minDist || dist == 0.0f) return;
    
    Vector2 normal = Vector2Scale(delta, 1.0f / dist);
    
    // 1. Resolve Penetration (avoid sticky balls)
    float overlap = minDist - dist;
    float totalMass = massA + massB;
    
    float shiftA = overlap * (massB / totalMass);
    float shiftB = overlap * (massA / totalMass);
    
    posA = Vector2Subtract(posA, Vector2Scale(normal, shiftA));
    posB = Vector2Add(posB, Vector2Scale(normal, shiftB));
    
    // 2. Impulse response
    Vector2 relativeVelocity = Vector2Subtract(velA, velB);
    float velAlongNormal = Vector2DotProduct(relativeVelocity, normal);
    
    // Only resolve if velocities are moving towards each other (overlap is expanding or constant)
    if (velAlongNormal <= 0.0f) return;
    
    float impulseScalar = -(1.0f + elasticity) * velAlongNormal;
    impulseScalar /= (1.0f / massA + 1.0f / massB);
    
    Vector2 impulse = Vector2Scale(normal, impulseScalar);
    velA = Vector2Add(velA, Vector2Scale(impulse, 1.0f / massA));
    velB = Vector2Subtract(velB, Vector2Scale(impulse, 1.0f / massB));
}
