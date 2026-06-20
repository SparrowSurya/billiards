#include "game.hpp"
#include "physics.hpp"
#include <raymath.h>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cstdio>

static Sound GenerateHitSound() {
    Wave wave = { 0 };
    wave.frameCount = 44100 * 0.07f; // 0.07 seconds
    wave.sampleRate = 44100;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = malloc(wave.frameCount * sizeof(short));
    
    short* data = (short*)wave.data;
    float frequency = 1350.0f; // High frequency pool ball "clack"
    for (unsigned int i = 0; i < wave.frameCount; ++i) {
        float time = (float)i / wave.sampleRate;
        float amplitude = expf(-75.0f * time); // Very rapid decay
        data[i] = (short)(32767.0f * amplitude * sinf(2.0f * PI * frequency * time));
    }
    
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

static Sound GenerateThudSound() {
    Wave wave = { 0 };
    wave.frameCount = 44100 * 0.12f; // 0.12 seconds
    wave.sampleRate = 44100;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = malloc(wave.frameCount * sizeof(short));
    
    short* data = (short*)wave.data;
    float frequency = 175.0f; // Cushion rubber thud
    for (unsigned int i = 0; i < wave.frameCount; ++i) {
        float time = (float)i / wave.sampleRate;
        float amplitude = expf(-35.0f * time);
        data[i] = (short)(32767.0f * amplitude * sinf(2.0f * PI * frequency * time));
    }
    
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

static Sound GeneratePocketSound() {
    Wave wave = { 0 };
    wave.frameCount = 44100 * 0.38f; // 0.38 seconds
    wave.sampleRate = 44100;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = malloc(wave.frameCount * sizeof(short));
    
    short* data = (short*)wave.data;
    for (unsigned int i = 0; i < wave.frameCount; ++i) {
        float time = (float)i / wave.sampleRate;
        // Sweeping low frequency "sunk/swish" sound
        float freq = 550.0f - time * 1000.0f;
        if (freq < 140.0f) freq = 140.0f;
        float amplitude = expf(-9.0f * time);
        data[i] = (short)(32767.0f * amplitude * sinf(2.0f * PI * freq * time));
    }
    
    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

Game::Game()
    : table(540.0f, 390.0f, 900.0f, 450.0f, 26.0f),
      cue(70.0f),
      state(STATE_PLAYING),
      mode(MODE_8BALL),
      shots(0),
      fouls(0),
      pocketedCount(0),
      isVictory(false),
      gameOverMessage(""),
      popupMessage(""),
      popupTimer(0.0f),
      audioInitialized(false),
      wasMoving(false),
      cueBallHitSomething(false) {
    
    Init();
}

Game::~Game() {
    CloseAudio();
}

void Game::Init() {
    InitAudio();
    ResetGame();
}

void Game::InitAudio() {
    InitAudioDevice();
    clackSound = GenerateHitSound();
    thudSound = GenerateThudSound();
    pocketSound = GeneratePocketSound();
    audioInitialized = true;
}

void Game::CloseAudio() {
    if (audioInitialized) {
        UnloadSound(clackSound);
        UnloadSound(thudSound);
        UnloadSound(pocketSound);
        CloseAudioDevice();
        audioInitialized = false;
    }
}

void Game::SetupRack() {
    balls.clear();
    
    float ballRadius = 14.0f;
    float startX = table.left + table.width * 0.72f;
    float centerY = table.top + table.height * 0.5f;
    
    // Add cue ball (number 0) at the kitchen spot (25% table width)
    balls.push_back(Ball({ table.left + table.width * 0.25f, centerY }, 0, ballRadius));
    
    // Snug fit multipliers: cos(30 deg) = 0.866
    float rowSpacing = ballRadius * 1.732f * 0.98f;
    float ballSpacing = ballRadius * 2.0f * 1.01f;
    
    // Predefined sequence of 15 balls to satisfy 8-ball rules:
    // - 8-ball is in center (Row 2, index 1)
    // - One back corner is solid (e.g. 4), other corner is striped (e.g. 15)
    int ballNumbers[15] = {
        1,       // Row 0
        9, 2,    // Row 1
        10, 8, 3,// Row 2 (8-ball in center)
        11, 6, 12, 5, // Row 3
        4, 13, 14, 7, 15 // Row 4 (Corner 4 solid, Corner 15 stripe)
    };
    
    int idx = 0;
    for (int row = 0; row < 5; ++row) {
        float x = startX + row * rowSpacing;
        for (int col = 0; col <= row; ++col) {
            float y = centerY + (col - row / 2.0f) * ballSpacing;
            balls.push_back(Ball({ x, y }, ballNumbers[idx++], ballRadius));
        }
    }
}

void Game::ResetGame() {
    state = STATE_PLAYING;
    shots = 0;
    fouls = 0;
    pocketedCount = 0;
    isVictory = false;
    wasMoving = false;
    cueBallHitSomething = false;
    popupMessage = "Championship Pool Started";
    popupTimer = 2.0f;
    
    SetupRack();
    cue.Reset();
}

static bool IsBallMoving(const Ball& b) {
    return !b.isPocketed && Vector2LengthSqr(b.velocity) > 0.0f;
}

void Game::HandlePhysics(float dt) {
    int subSteps = 12;
    float stepDt = dt / subSteps;
    float ballRadius = balls[0].radius;
    float elasticity = 0.98f;
    float cushionElasticity = 0.82f;
    float friction = 150.0f; // Friction constant (deceleration px/s^2)
    
    for (int step = 0; step < subSteps; ++step) {
        // 1. Position Integration
        for (auto& ball : balls) {
            ball.Update(stepDt);
        }
        
        // 2. Apply Rolling Friction
        for (auto& ball : balls) {
            if (!ball.isPocketed && !ball.isAnimatingPocket) {
                float speed = Vector2Length(ball.velocity);
                if (speed > 0.0f) {
                    float newSpeed = speed - friction * stepDt;
                    if (newSpeed <= 3.5f) {
                        ball.velocity = Vector2Zero();
                    } else {
                        ball.velocity = Vector2Scale(Vector2Normalize(ball.velocity), newSpeed);
                    }
                }
            }
        }
        
        // 3. Iterative Constraint Resolution (4 iterations for snug packed balls distribution)
        for (int iter = 0; iter < 4; ++iter) {
            // 3.1 Cushion Collisions (Wall bounces)
            for (auto& ball : balls) {
                if (ball.isPocketed || ball.isAnimatingPocket) continue;
                
                for (const auto& cushion : table.cushions) {
                    Vector2 closest = Physics::ClosestPointOnSegment(ball.position, cushion.p1, cushion.p2);
                    Vector2 delta = Vector2Subtract(ball.position, closest);
                    float dist = Vector2Length(delta);
                    
                    if (dist < ball.radius && dist > 0.0f) {
                        // Penetration resolution
                        float overlap = ball.radius - dist;
                        Vector2 normal = Vector2Scale(delta, 1.0f / dist);
                        ball.position = Vector2Add(ball.position, Vector2Scale(normal, overlap));
                        
                        // Bounce response
                        float vn = Vector2DotProduct(ball.velocity, normal);
                        if (vn < 0.0f) {
                            ball.velocity = Vector2Subtract(ball.velocity, Vector2Scale(normal, (1.0f + cushionElasticity) * vn));
                            
                            // Play bounce audio (only on first iteration to avoid duplicates)
                            if (iter == 0 && audioInitialized && Vector2Length(ball.velocity) > 15.0f) {
                                float vol = std::min(1.0f, Vector2Length(ball.velocity) / 450.0f);
                                SetSoundVolume(thudSound, vol);
                                PlaySound(thudSound);
                            }
                        }
                    }
                }
            }
            
            // 3.2 Ball-to-Ball Collisions
            for (size_t i = 0; i < balls.size(); ++i) {
                if (balls[i].isPocketed || balls[i].isAnimatingPocket) continue;
                
                for (size_t j = i + 1; j < balls.size(); ++j) {
                    if (balls[j].isPocketed || balls[j].isAnimatingPocket) continue;
                    
                    Vector2 posA = balls[i].position;
                    Vector2 posB = balls[j].position;
                    float dist = Vector2Distance(posA, posB);
                    
                    if (dist < ballRadius * 2.0f) {
                        // Resolve penetration & calculate velocities
                        Physics::ResolveBallCollision(balls[i].position, balls[i].velocity, balls[i].mass,
                                                      balls[j].position, balls[j].velocity, balls[j].mass,
                                                      ballRadius, elasticity);
                        
                        // Track if cue ball (balls[0]) hit any object ball
                        if (i == 0 || j == 0) {
                            cueBallHitSomething = true;
                        }
                        
                        // Play hit sound (only on first iteration to avoid duplicates)
                        if (iter == 0 && audioInitialized) {
                            float relSpeed = Vector2Length(Vector2Subtract(balls[i].velocity, balls[j].velocity));
                            if (relSpeed > 10.0f) {
                                float vol = std::min(1.0f, relSpeed / 500.0f);
                                SetSoundVolume(clackSound, vol);
                                SetSoundPitch(clackSound, 0.9f + ((float)rand() / RAND_MAX) * 0.2f);
                                PlaySound(clackSound);
                            }
                        }
                    }
                }
            }
        }
        
        // 4. Pockets Overlap Check
        for (auto& ball : balls) {
            if (ball.isPocketed || ball.isAnimatingPocket) continue;
            
            for (const auto& pocket : table.pockets) {
                float dist = Vector2Distance(ball.position, pocket.position);
                // Sink threshold slightly inset (0.92 of pocket radius)
                if (dist < pocket.radius * 0.92f) {
                    ball.StartPocketing(pocket.position);
                    
                    if (audioInitialized) {
                        PlaySound(pocketSound);
                    }
                    break;
                }
            }
        }
    }
}

void Game::CheckTurnEnding() {
    // 1. Evaluate Cue Ball Scratch
    bool scratch = balls[0].isPocketed;
    
    // Count remaining active object balls (excluding cue 0 and 8-ball)
    int activeObjects = 0;
    bool eightBallPocketed = false;
    
    for (const auto& b : balls) {
        if (b.number == 8) {
            eightBallPocketed = b.isPocketed;
        } else if (b.number != 0) {
            if (!b.isPocketed) activeObjects++;
        }
    }
    
    // Count total pocketed object balls
    int count = 0;
    for (const auto& b : balls) {
        if (b.number != 0 && b.isPocketed) count++;
    }
    pocketedCount = count;

    if (mode == MODE_8BALL) {
        if (eightBallPocketed) {
            if (activeObjects > 0) {
                // Lost: sunk 8-ball early
                state = STATE_GAMEOVER;
                isVictory = false;
                gameOverMessage = "DEFEAT: 8-Ball pocketed too early!";
            } else {
                if (scratch) {
                    // Pocketed 8-ball but scratched: also a loss in standard pool rules
                    state = STATE_GAMEOVER;
                    isVictory = false;
                    gameOverMessage = "DEFEAT: Pocketed 8-ball, but scratched!";
                } else {
                    // Win: 8-ball sunk last
                    state = STATE_GAMEOVER;
                    isVictory = true;
                    gameOverMessage = "VICTORY: Table Cleared!";
                }
            }
            return;
        }
        
        if (scratch) {
            fouls++;
            state = STATE_FOUL_PLACEMENT;
            popupMessage = "FOUL: Scratch! Cue ball pocketed.";
            popupTimer = 2.5f;
            balls[0].Reset({ table.left + table.width * 0.25f, table.top + table.height * 0.5f });
        } else if (!cueBallHitSomething) {
            fouls++;
            state = STATE_FOUL_PLACEMENT;
            popupMessage = "FOUL: Cue ball hit nothing.";
            popupTimer = 2.5f;
        }
    } else {
        // PRACTICE MODE (Sandbox: no rules, just respawn key elements)
        if (scratch) {
            balls[0].Reset({ table.left + table.width * 0.25f, table.top + table.height * 0.5f });
            popupMessage = "Scratch (Respawned)";
            popupTimer = 1.5f;
        }
        if (eightBallPocketed) {
            // Respawn 8-ball at foot spot
            for (auto& b : balls) {
                if (b.number == 8) {
                    b.Reset({ table.left + table.width * 0.72f, table.top + table.height * 0.5f });
                    break;
                }
            }
            popupMessage = "8-Ball Sunk (Respawned)";
            popupTimer = 1.5f;
        }
    }
}

void Game::FireCueStick() {
    float force = cue.GetForce();
    // Fire opposite of cue angle (stick pushes forward along the pointer)
    Vector2 aimDir = Vector2{ cosf(cue.angle), sinf(cue.angle) };
    
    balls[0].velocity = Vector2Scale(aimDir, force);
    shots++;
    cueBallHitSomething = false;
    cue.isVisible = false;
    
    if (audioInitialized) {
        SetSoundVolume(clackSound, 0.7f);
        PlaySound(clackSound);
    }
}

void Game::Update(float dt) {
    if (popupTimer > 0.0f) {
        popupTimer -= dt;
    }
    
    // Check Header Button clicks
    Vector2 mouse = GetMousePosition();
    Rectangle toggleBtn = { 800, 28, 120, 40 };
    Rectangle restartBtn = { 940, 28, 110, 40 };
    
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        if (CheckCollisionPointRec(mouse, restartBtn)) {
            ResetGame();
            return;
        }
        if (CheckCollisionPointRec(mouse, toggleBtn)) {
            mode = (mode == MODE_8BALL) ? MODE_PRACTICE : MODE_8BALL;
            ResetGame();
            return;
        }
    }
    
    if (state == STATE_GAMEOVER) {
        if (IsKeyPressed(KEY_SPACE)) {
            ResetGame();
        }
        return;
    }
    
    // Determine if any balls are in motion
    bool moving = false;
    for (const auto& ball : balls) {
        if (IsBallMoving(ball) || ball.isAnimatingPocket) {
            moving = true;
            break;
        }
    }
    
    if (state == STATE_PLAYING) {
        if (moving) {
            wasMoving = true;
            HandlePhysics(dt);
        } else {
            if (wasMoving) {
                wasMoving = false;
                CheckTurnEnding();
            }
            
            // Allow aiming when everything is completely stationary
            if (state == STATE_PLAYING) {
                cue.Update(balls[0].position, balls[0].radius, false, dt);
                if (cue.ShouldFire()) {
                    FireCueStick();
                }
                if (IsMouseButtonReleased(MOUSE_LEFT_BUTTON)) {
                    cue.Reset();
                }
            }
        }
    } else if (state == STATE_FOUL_PLACEMENT) {
        // Place cue ball with cursor
        float r = balls[0].radius;
        Vector2 pos = mouse;
        
        // Clamp to felt boundaries
        pos.x = std::max(table.left + r, std::min(pos.x, table.right - r));
        pos.y = std::max(table.top + r, std::min(pos.y, table.bottom - r));
        
        // Update visual position of cue ball
        balls[0].position = pos;
        balls[0].velocity = Vector2Zero();
        
        // Check overlap with other balls
        bool overlap = false;
        for (size_t i = 1; i < balls.size(); ++i) {
            if (!balls[i].isPocketed && Vector2Distance(pos, balls[i].position) < r * 2.0f) {
                overlap = true;
                break;
            }
        }
        
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && !overlap) {
            balls[0].Reset(pos);
            state = STATE_PLAYING;
            cue.Reset();
            popupMessage = "Ball Placed";
            popupTimer = 1.5f;
        }
    }
}

void Game::Draw() const {
    // slate dark background
    ClearBackground(Color{ 12, 17, 24, 255 });
    
    // Draw table felt, rails, pockets
    table.Draw();
    
    // Draw all balls (skip index 0 if placing, handled separately)
    for (size_t i = 0; i < balls.size(); ++i) {
        if (i == 0 && state == STATE_FOUL_PLACEMENT) continue;
        balls[i].Draw();
    }
    
    // If placing cue ball, draw it with validity highlighting
    if (state == STATE_FOUL_PLACEMENT) {
        float r = balls[0].radius;
        Vector2 pos = balls[0].position;
        
        // Check overlap
        bool overlap = false;
        for (size_t i = 1; i < balls.size(); ++i) {
            if (!balls[i].isPocketed && Vector2Distance(pos, balls[i].position) < r * 2.0f) {
                overlap = true;
                break;
            }
        }
        
        // Draw shadow
        DrawCircleV(Vector2Add(pos, Vector2{ 2.5f, 2.5f }), r, Color{ 0, 0, 0, 100 });
        
        // Draw ball body
        if (overlap) {
            DrawCircleV(pos, r, Color{ 220, 60, 60, 180 }); // Red warning
            DrawCircleLinesV(pos, r, Color{ 255, 100, 100, 255 });
        } else {
            DrawCircleV(pos, r, Color{ 245, 245, 245, 160 }); // White semitransparent placement
            DrawCircleLinesV(pos, r, Color{ 255, 255, 255, 220 });
        }
        
        // spec highlight
        DrawCircleV(Vector2Add(pos, Vector2{ -r * 0.3f, -r * 0.3f }), r * 0.22f, Color{ 255, 255, 255, 100 });
    }
    
    // Draw aiming guidelines and cue stick
    if (state == STATE_PLAYING && !wasMoving) {
        cue.DrawGuidelines(balls[0].position, balls[0].radius, balls, table);
        cue.Draw(balls[0].position, balls[0].radius);
    }
    
    // 5. Glassmorphic Header Bar HUD
    DrawRectangle(0, 0, 1080, 100, Color{ 14, 22, 34, 230 });
    DrawLine(0, 100, 1080, 100, Color{ 36, 60, 96, 255 });
    
    // Header texts
    DrawText("CHAMPIONSHIP BILLIARDS", 30, 20, 22, Color{ 230, 240, 255, 255 });
    
    const char* modeText = (mode == MODE_8BALL) ? "SOLO 8-BALL PRACTICE" : "FREE PLAY SANDBOX";
    DrawText(modeText, 30, 48, 11, Color{ 120, 150, 185, 255 });
    
    // Remaining Active Balls Tray (15 little dots in HUD)
    float trayStartX = 30.0f;
    float trayY = 78.0f;
    DrawText("Remaining Balls:", trayStartX, trayY - 14.0f, 9, Color{ 100, 120, 145, 255 });
    for (int i = 1; i <= 15; ++i) {
        float ballX = trayStartX + (i - 1) * 16.0f;
        
        // Find if ball is pocketed
        bool pocketed = true;
        Color col = WHITE;
        for (const auto& b : balls) {
            if (b.number == i) {
                pocketed = b.isPocketed;
                col = b.color;
                break;
            }
        }
        
        if (pocketed) {
            DrawCircle(ballX, trayY, 5.0f, Color{ 30, 42, 54, 255 });
        } else {
            DrawCircle(ballX, trayY, 5.0f, col);
            if (i > 8) { // Stripe inner white core
                DrawCircle(ballX, trayY, 1.8f, WHITE);
            }
        }
    }
    
    // Scoreboard stats (Center of HUD)
    int statsX = 400;
    DrawText("SHOTS", statsX, 22, 10, Color{ 100, 120, 145, 255 });
    char shotStr[10];
    sprintf(shotStr, "%02d", shots);
    DrawText(shotStr, statsX, 36, 26, Color{ 230, 240, 255, 255 });
    
    int statsX2 = 500;
    DrawText("FOULS", statsX2, 22, 10, Color{ 100, 120, 145, 255 });
    char foulStr[10];
    sprintf(foulStr, "%02d", fouls);
    DrawText(foulStr, statsX2, 36, 26, (fouls > 0) ? Color{ 230, 100, 100, 255 } : Color{ 230, 240, 255, 255 });
    
    int statsX3 = 600;
    DrawText("SUNK", statsX3, 22, 10, Color{ 100, 120, 145, 255 });
    char sunkStr[10];
    sprintf(sunkStr, "%02d/15", pocketedCount);
    DrawText(sunkStr, statsX3, 36, 26, Color{ 110, 210, 130, 255 });
    
    // Draw Buttons
    Vector2 mouse = GetMousePosition();
    Rectangle toggleBtn = { 800, 28, 120, 40 };
    Rectangle restartBtn = { 940, 28, 110, 40 };
    
    bool hoverToggle = CheckCollisionPointRec(mouse, toggleBtn);
    bool hoverRestart = CheckCollisionPointRec(mouse, restartBtn);
    
    DrawRectangleRounded(toggleBtn, 0.22f, 4, hoverToggle ? Color{ 36, 60, 96, 255 } : Color{ 22, 36, 56, 255 });
    DrawRectangleRoundedLines(toggleBtn, 0.22f, 4, Color{ 48, 80, 128, 255 });
    DrawText((mode == MODE_8BALL) ? "8-BALL MODE" : "SANDBOX", 815, 42, 11, Color{ 210, 230, 255, 255 });
    
    DrawRectangleRounded(restartBtn, 0.22f, 4, hoverRestart ? Color{ 36, 60, 96, 255 } : Color{ 22, 36, 56, 255 });
    DrawRectangleRoundedLines(restartBtn, 0.22f, 4, Color{ 48, 80, 128, 255 });
    DrawText("RESET TABLE", 955, 42, 11, Color{ 210, 230, 255, 255 });
    
    // 6. Draw Power Indicator Bar (Bottom Left)
    if (state == STATE_PLAYING && cue.isAiming) {
        float powerVal = cue.pullDistance / cue.maxPullDistance;
        float barWidth = 280.0f;
        float fillWidth = powerVal * barWidth;
        
        float barX = table.left;
        float barY = table.bottom + 26.0f;
        
        DrawText("POWER", barX, barY - 14.0f, 9, Color{ 100, 120, 145, 255 });
        
        // Container
        DrawRectangle(barX, barY, barWidth, 10, Color{ 22, 32, 48, 255 });
        DrawRectangleLines(barX - 1, barY - 1, barWidth + 2, 12, Color{ 48, 80, 128, 255 });
        
        // Fill Gradient
        Color startCol = Color{ 40, 180, 220, 255 }; // cyan
        Color endCol = Color{ 230, 60, 60, 255 };    // red
        
        if (fillWidth > 0.0f) {
            DrawRectangleGradientH(barX, barY, fillWidth, 10, startCol, endCol);
        }
    }
    
    // 7. Placement Instructions overlay
    if (state == STATE_FOUL_PLACEMENT) {
        const char* inst = "FOUL PLACEMENT: Drag & Left-Click to place Cue Ball anywhere on felt (cannot overlap balls)";
        int w = MeasureText(inst, 12);
        DrawRectangleRounded(Rectangle{ 540.0f - w / 2.0f - 15.0f, table.bottom + 22.0f, w + 30.0f, 24.0f }, 0.25f, 4, Color{ 14, 22, 34, 220 });
        DrawText(inst, 540 - w / 2, table.bottom + 28, 12, Color{ 235, 195, 30, 255 });
    }
    
    // 8. Popup message overlays
    if (popupTimer > 0.0f && popupMessage != nullptr) {
        float alpha = std::min(1.0f, popupTimer / 0.5f);
        int w = MeasureText(popupMessage, 12);
        
        Color bg = Color{ 14, 22, 34, (unsigned char)(220 * alpha) };
        Color txt = Color{ 230, 240, 255, (unsigned char)(255 * alpha) };
        
        DrawRectangleRounded(Rectangle{ 540.0f - w / 2.0f - 15.0f, 650.0f, w + 30.0f, 28.0f }, 0.25f, 4, bg);
        DrawRectangleRoundedLines(Rectangle{ 540.0f - w / 2.0f - 15.0f, 650.0f, w + 30.0f, 28.0f }, 0.25f, 4, Color{ 48, 80, 128, (unsigned char)(150 * alpha) });
        
        DrawText(popupMessage, 540 - w / 2, 658, 12, txt);
    }
    
    // 9. Game Over Screen Overlay
    if (state == STATE_GAMEOVER) {
        // translucent dark overlay
        DrawRectangle(0, 0, 1080, 720, Color{ 6, 12, 22, 200 });
        
        Color textCol = isVictory ? Color{ 110, 210, 130, 255 } : Color{ 230, 80, 80, 255 };
        
        int w1 = MeasureText(gameOverMessage, 28);
        DrawText(gameOverMessage, 540 - w1 / 2, 310, 28, textCol);
        
        char statsSummary[64];
        sprintf(statsSummary, "Shots: %d  |  Fouls: %d", shots, fouls);
        int w2 = MeasureText(statsSummary, 16);
        DrawText(statsSummary, 540 - w2 / 2, 360, 16, Color{ 160, 185, 215, 255 });
        
        const char* subInst = "Press SPACE to restart, or click RESET TABLE in header";
        int w3 = MeasureText(subInst, 12);
        DrawText(subInst, 540 - w3 / 2, 400, 12, Color{ 110, 130, 155, 255 });
    }
}
