#include "game.hpp"
#include "app.h"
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
      cueBallHitSomething(false),
      modelsLoaded(false) {
    
    Init();
}

Game::~Game() {
    CloseAudio();
    Unload3DAssets();
}

void Game::Init() {
    InitAudio();
    Load3DAssets();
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

void Game::Load3DAssets() {
    // 1. Load a unit sphere mesh (radius 1.0f). We scale it during drawing to match the actual ball radius.
    ballModel = LoadModelFromMesh(GenMeshSphere(1.0f, 32, 32));
    
    // Load system TTF font for high-quality ball numbers
    Font ballFont = LoadFontEx("/usr/share/fonts/liberation/LiberationSans-Bold.ttf", 64, NULL, 0);
    bool useDefaultFallback = (ballFont.texture.id == 0);
    
    // 2. Generate procedurally textured images for all 16 balls and load them as Texture2D maps
    for (int i = 0; i < 16; ++i) {
        int w = 256;
        int h = 512;
        
        Color baseCol;
        if (i == 0) baseCol = Color{ 252, 250, 242, 255 }; // Cream Cue ball
        else if (i == 8) baseCol = Color{ 15, 15, 15, 255 }; // Deep Black 8-ball
        else {
            // Striped balls start with white base, solid balls use the colored base
            if (i > 8) baseCol = WHITE;
            else {
                switch (i) {
                    case 1: baseCol = Color{ 235, 195, 30, 255 }; break;  // Yellow
                    case 2: baseCol = Color{ 25, 75, 160, 255 }; break;   // Blue
                    case 3: baseCol = Color{ 210, 35, 40, 255 }; break;   // Red
                    case 4: baseCol = Color{ 95, 45, 140, 255 }; break;   // Purple
                    case 5: baseCol = Color{ 235, 110, 30, 255 }; break;  // Orange
                    case 6: baseCol = Color{ 20, 115, 60, 255 }; break;   // Green
                    case 7: baseCol = Color{ 120, 35, 35, 255 }; break;   // Maroon/Brown
                    default: baseCol = WHITE; break;
                }
            }
        }
        
        Image img = GenImageColor(w, h, baseCol);
        
        // Draw vertical colored stripe for striped balls (9 to 15)
        if (i > 8) {
            Color stripeCol;
            switch (i - 8) {
                case 1: stripeCol = Color{ 235, 195, 30, 255 }; break;  // Yellow
                case 2: stripeCol = Color{ 25, 75, 160, 255 }; break;   // Blue
                case 3: stripeCol = Color{ 210, 35, 40, 255 }; break;   // Red
                case 4: stripeCol = Color{ 95, 45, 140, 255 }; break;   // Purple
                case 5: stripeCol = Color{ 235, 110, 30, 255 }; break;  // Orange
                case 6: stripeCol = Color{ 20, 115, 60, 255 }; break;   // Green
                case 7: stripeCol = Color{ 120, 35, 35, 255 }; break;   // Maroon/Brown
                default: stripeCol = WHITE; break;
            }
            ImageDrawRectangle(&img, w * 0.25f, 0, w * 0.5f, h, stripeCol);
        }
        
        // Draw number plates (white circles) and the number text
        if (i != 0) { // Cue ball does not have number plates
            // Draw dual white circles centered in both hemispheres
            ImageDrawCircle(&img, w * 0.5f, h * 0.25f, 42, WHITE);
            ImageDrawCircle(&img, w * 0.5f, h * 0.75f, 42, WHITE);
            
            char numStr[4];
            sprintf(numStr, "%d", i);
            
            Font fontToUse = useDefaultFallback ? GetFontDefault() : ballFont;
            float fontSpacing = useDefaultFallback ? 1.0f : 0.0f;
            float fontSize = 44.0f;
            
            Vector2 textDim = MeasureTextEx(fontToUse, numStr, fontSize, fontSpacing);
            if (textDim.x < 1.0f) textDim.x = 1.0f;
            if (textDim.y < 1.0f) textDim.y = 1.0f;
            
            // Draw Circle 1 text (rotated CCW, flipped horizontally to map correct direction)
            {
                Image textImg = GenImageColor(textDim.x, textDim.y, BLANK);
                ImageDrawTextEx(&textImg, fontToUse, numStr, Vector2{ 0, 0 }, fontSize, fontSpacing, Color{ 15, 15, 15, 255 });
                ImageRotateCCW(&textImg);
                ImageFlipHorizontal(&textImg);
                int destX = (int)(w * 0.5f) - textImg.width / 2;
                int destY = (int)(h * 0.25f) - textImg.height / 2;
                ImageDraw(&img, textImg, Rectangle{ 0.0f, 0.0f, (float)textImg.width, (float)textImg.height }, Rectangle{ (float)destX, (float)destY, (float)textImg.width, (float)textImg.height }, WHITE);
                UnloadImage(textImg);
            }
            
            // Draw Circle 2 text (rotated CW, flipped horizontally to map correct direction)
            {
                Image textImg = GenImageColor(textDim.x, textDim.y, BLANK);
                ImageDrawTextEx(&textImg, fontToUse, numStr, Vector2{ 0, 0 }, fontSize, fontSpacing, Color{ 15, 15, 15, 255 });
                ImageRotateCW(&textImg);
                ImageFlipHorizontal(&textImg);
                int destX = (int)(w * 0.5f) - textImg.width / 2;
                int destY = (int)(h * 0.75f) - textImg.height / 2;
                ImageDraw(&img, textImg, Rectangle{ 0.0f, 0.0f, (float)textImg.width, (float)textImg.height }, Rectangle{ (float)destX, (float)destY, (float)textImg.width, (float)textImg.height }, WHITE);
                UnloadImage(textImg);
            }
        }
        
        ballTextures[i] = LoadTextureFromImage(img);
        SetTextureFilter(ballTextures[i], TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(ballTextures[i], TEXTURE_WRAP_REPEAT);
        UnloadImage(img);
    }
    
    if (!useDefaultFallback) {
        UnloadFont(ballFont);
    }
    
    // 3. Generate soft radial shadow texture
    Image shadowImg = GenImageColor(64, 64, BLANK);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            float dx = x - 31.5f;
            float dy = y - 31.5f;
            float dist = sqrtf(dx*dx + dy*dy);
            float t = dist / 32.0f;
            if (t < 1.0f) {
                float alpha = (1.0f - t) * (1.0f - t); // Quadratic falloff for soft shadow edges
                Color col = Color{ 0, 0, 0, (unsigned char)(alpha * 160) };
                ImageDrawPixel(&shadowImg, x, y, col);
            }
        }
    }
    shadowTex = LoadTextureFromImage(shadowImg);
    UnloadImage(shadowImg);
    
    modelsLoaded = true;
}

void Game::Unload3DAssets() {
    if (modelsLoaded) {
        UnloadModel(ballModel);
        UnloadTexture(shadowTex);
        for (int i = 0; i < 16; ++i) {
            UnloadTexture(ballTextures[i]);
        }
        modelsLoaded = false;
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
    
    // Pixel-perfect fixed overhead 3D Orthographic camera
    camera.position = Vector3{ 540.0f, 150.0f, 360.0f };
    camera.target = Vector3{ 540.0f, 0.0f, 360.0f };
    camera.up = Vector3{ 0.0f, 0.0f, -1.0f }; // pointing Z-negative (up on screen)
    camera.fovy = 720.0f; // Screen height in pixels
    camera.projection = CAMERA_ORTHOGRAPHIC;
    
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
    Vector2 mouse = GetScaledMousePosition();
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
    // 1. Draw 2D felt, cushions, and rails
    ClearBackground(Color{ 10, 15, 22, 255 });
    table.Draw();
    
    // 2. Draw 3D World (Balls & Cue Stick) using fixed Orthographic Camera
    BeginMode3D(camera);
    
    // Draw Balls in 3D (shadows + textured rolling spheres)
    for (size_t i = 0; i < balls.size(); ++i) {
        if (balls[i].isPocketed) continue;
        if (i == 0 && state == STATE_FOUL_PLACEMENT) continue;
        
        float currentRadius = balls[i].radius * balls[i].pocketingScale;
        Vector3 pos3D = Vector3{ balls[i].position.x, currentRadius, balls[i].position.y };
        
        // Draw soft shadow flat on felt (Y = 0.05f, billboard size slightly larger than ball diameter)
        Vector3 shadowPos = { balls[i].position.x, 0.05f, balls[i].position.y };
        DrawBillboard(camera, shadowTex, shadowPos, currentRadius * 2.3f, WHITE);
        
        // Bind the pregenerated ball texture to the sphere material
        ballModel.materials[0].maps[MATERIAL_MAP_ALBEDO].texture = ballTextures[balls[i].number];
        
        Vector3 rotAxis;
        float rotAngle;
        QuaternionToAxisAngle(balls[i].orientation, &rotAxis, &rotAngle);
        
        // Render textured sphere scaled by its physics radius
        DrawModelEx(ballModel, pos3D, rotAxis, rotAngle * RAD2DEG, Vector3{ currentRadius, currentRadius, currentRadius }, WHITE);
    }
    
    // Draw 3D guidelines and 3D Cue Stick
    if (state == STATE_PLAYING && cue.isVisible && !wasMoving) {
        Vector2 cueBallPos = balls[0].position;
        float ballRadius = balls[0].radius;
        Vector2 aimDir = Vector2{ cosf(cue.angle), sinf(cue.angle) };
        
        float minX = table.left + ballRadius;
        float maxX = table.right - ballRadius;
        float minY = table.top + ballRadius;
        float maxY = table.bottom - ballRadius;
        
        float tCushion = 10000.0f;
        
        if (aimDir.x > 0.0f) tCushion = std::min(tCushion, (maxX - cueBallPos.x) / aimDir.x);
        else if (aimDir.x < 0.0f) tCushion = std::min(tCushion, (minX - cueBallPos.x) / aimDir.x);
        
        if (aimDir.y > 0.0f) tCushion = std::min(tCushion, (maxY - cueBallPos.y) / aimDir.y);
        else if (aimDir.y < 0.0f) tCushion = std::min(tCushion, (minY - cueBallPos.y) / aimDir.y);
        
        int closestBallIdx = -1;
        float closestBallT = tCushion;
        float targetDist = ballRadius * 2.0f;
        
        for (size_t i = 0; i < balls.size(); ++i) {
            const auto& ball = balls[i];
            if (ball.number == 0 || ball.isPocketed) continue;
            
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
        
        Vector3 cue3D = { cueBallPos.x, ballRadius, cueBallPos.y };
        Vector3 ghost3D = { cueBallPos.x + aimDir.x * closestBallT, ballRadius, cueBallPos.y + aimDir.y * closestBallT };
        
        // Draw dotted 3D line
        Vector3 delta = Vector3Subtract(ghost3D, cue3D);
        float dist = Vector3Length(delta);
        Vector3 dir = Vector3Scale(delta, 1.0f / dist);
        
        float step = 8.0f;
        for (float s = 10.0f; s < dist; s += step * 2.0f) {
            float len = std::min(step, dist - s);
            Vector3 p1 = Vector3Add(cue3D, Vector3Scale(dir, s));
            Vector3 p2 = Vector3Add(cue3D, Vector3Scale(dir, s + len));
            p1.y = 0.5f; // Lift slightly above felt surface to prevent z-fighting
            p2.y = 0.5f;
            DrawLine3D(p1, p2, Color{ 255, 255, 255, 140 });
        }
        
        // Draw ghost ball as a flat grey circle on the table felt at the target/collision point
        DrawCircle3D(Vector3{ ghost3D.x, 0.05f, ghost3D.z }, ballRadius, Vector3{ 1.0f, 0.0f, 0.0f }, 90.0f, Color{ 150, 150, 150, 120 });
        
        if (closestBallIdx != -1) {
            const auto& targetBall = balls[closestBallIdx];
            Vector3 target3D = { targetBall.position.x, ballRadius, targetBall.position.y };
            
            // Target exit vector
            Vector3 normal = Vector3Normalize(Vector3Subtract(target3D, ghost3D));
            Vector3 targetExitEnd = Vector3Add(target3D, Vector3Scale(normal, 35.0f));
            target3D.y = 0.5f;
            targetExitEnd.y = 0.5f;
            DrawLine3D(target3D, targetExitEnd, Color{ 235, 195, 30, 180 });
            
            // Cue exit vector
            Vector3 aimDir3D = { aimDir.x, 0.0f, aimDir.y };
            float dot = Vector3DotProduct(aimDir3D, normal);
            Vector3 cueExitDir = Vector3Subtract(aimDir3D, Vector3Scale(normal, dot));
            if (Vector3LengthSqr(cueExitDir) > 0.0f) {
                cueExitDir = Vector3Normalize(cueExitDir);
                Vector3 cueExitEnd = Vector3Add(ghost3D, Vector3Scale(cueExitDir, 35.0f));
                ghost3D.y = 0.5f;
                cueExitEnd.y = 0.5f;
                DrawLine3D(ghost3D, cueExitEnd, Color{ 255, 255, 255, 180 });
            }
        } else {
            // Reflection Z/X line
            Vector2 reflectDir = aimDir;
            if (std::abs(ghost3D.x - minX) < 1.0f || std::abs(ghost3D.x - maxX) < 1.0f) reflectDir.x = -reflectDir.x;
            if (std::abs(ghost3D.z - minY) < 1.0f || std::abs(ghost3D.z - maxY) < 1.0f) reflectDir.y = -reflectDir.y;
            reflectDir = Vector2Normalize(reflectDir);
            
            Vector3 reflectEnd = Vector3Add(ghost3D, Vector3{ reflectDir.x * 35.0f, 0.0f, reflectDir.y * 35.0f });
            ghost3D.y = 0.5f;
            reflectEnd.y = 0.5f;
            DrawLine3D(ghost3D, reflectEnd, Color{ 255, 255, 255, 140 });
        }
        
        // Draw 3D Cue Stick (specular tapered cylinder)
        Vector3 aimDir3D = { aimDir.x, 0.0f, aimDir.y };
        float startOffset = ballRadius + cue.pullDistance * 1.6f + 20.0f;
        float shaftLength = 210.0f;
        float buttLength = 90.0f;
        
        Vector3 pTip = Vector3Subtract(cue3D, Vector3Scale(aimDir3D, startOffset));
        Vector3 pMid = Vector3Subtract(pTip, Vector3Scale(aimDir3D, shaftLength));
        Vector3 pButt = Vector3Subtract(pMid, Vector3Scale(aimDir3D, buttLength));
        
        // Draw floating shadow on the felt
        Vector3 shadowOffset = { 3.5f, -pTip.y + 0.1f, 3.5f }; // flat on felt
        DrawCylinderEx(Vector3Add(pMid, shadowOffset), Vector3Add(pTip, shadowOffset), 1.4f, 0.9f, 8, Color{ 0, 0, 0, 90 });
        DrawCylinderEx(Vector3Add(pButt, shadowOffset), Vector3Add(pMid, shadowOffset), 2.2f, 1.4f, 8, Color{ 0, 0, 0, 90 });
        
        // Shaft (maple cream cylinder)
        DrawCylinderEx(pMid, pTip, 1.4f, 0.9f, 8, Color{ 245, 235, 215, 255 });
        // Butt (walnut dark wood cylinder)
        DrawCylinderEx(pButt, pMid, 2.2f, 1.4f, 8, Color{ 55, 30, 15, 255 });
        // Joint ring (brass accents)
        DrawCylinderEx(Vector3Subtract(pMid, Vector3Scale(aimDir3D, -1.0f)), Vector3Add(pMid, Vector3Scale(aimDir3D, -1.0f)), 1.5f, 1.5f, 8, Color{ 195, 155, 55, 255 });
        // White ferrule tip
        Vector3 pFerruleEnd = Vector3Subtract(pTip, Vector3Scale(aimDir3D, -3.5f));
        DrawCylinderEx(pTip, pFerruleEnd, 0.9f, 0.9f, 8, Color{ 240, 240, 240, 255 });
        // Chalked tip
        Vector3 pLeatherEnd = Vector3Subtract(pTip, Vector3Scale(aimDir3D, -6.0f));
        DrawCylinderEx(pFerruleEnd, pLeatherEnd, 0.9f, 0.9f, 8, Color{ 90, 150, 210, 255 });
    }
    
    // Draw cue ball in placement state
    if (state == STATE_FOUL_PLACEMENT) {
        float r = balls[0].radius;
        
        // Check overlap
        bool overlap = false;
        for (size_t i = 1; i < balls.size(); ++i) {
            if (!balls[i].isPocketed && Vector2Distance(balls[0].position, balls[i].position) < r * 2.0f) {
                overlap = true;
                break;
            }
        }
        
        // Draw soft shadow
        Vector3 shadowPos = { balls[0].position.x, 0.05f, balls[0].position.y };
        DrawBillboard(camera, shadowTex, shadowPos, r * 2.4f, WHITE);
        
        // Draw placement ball as a flat circle on the table felt (red warning for overlap, white/grey for valid)
        Color placeCol = overlap ? Color{ 220, 60, 60, 160 } : Color{ 245, 245, 245, 140 };
        DrawCircle3D(Vector3{ balls[0].position.x, 0.06f, balls[0].position.y }, r, Vector3{ 1.0f, 0.0f, 0.0f }, 90.0f, placeCol);
    }
    
    EndMode3D();
    
    // 3. Draw Volumetric Shading & Gloss Specular Highlight Overlays
    for (size_t i = 0; i < balls.size(); ++i) {
        const auto& ball = balls[i];
        if (ball.isPocketed) continue;
        if (i == 0 && state == STATE_FOUL_PLACEMENT) continue;
        
        float currentRadius = ball.radius * ball.pocketingScale;
        Vector3 center3D = { ball.position.x, currentRadius, ball.position.y };
        Vector3 edge3D = { ball.position.x, currentRadius + currentRadius, ball.position.y };
        
        Vector2 centerScreen = GetWorldToScreen(center3D, camera);
        Vector2 edgeScreen = GetWorldToScreen(edge3D, camera);
        
        float screenRadius = Vector2Distance(centerScreen, edgeScreen);
        
        if (screenRadius > 2.0f && centerScreen.x >= 0 && centerScreen.x <= 1080 && centerScreen.y >= 0 && centerScreen.y <= 720) {
            // A. Soft spherical shading vignette (simulates 3D Lambertian diffuse lighting)
            // Fades from transparent in the center to dark grey/black at the edges
            DrawCircleGradient((int)centerScreen.x, (int)centerScreen.y, screenRadius * 1.02f, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 85 });
            
            // B. High-gloss specular highlight spot (simulates smooth overhead lighting reflection)
            // Offset top-left, fades from bright white at the center to transparent
            Vector2 highlightPos = { centerScreen.x - screenRadius * 0.32f, centerScreen.y - screenRadius * 0.32f };
            DrawCircleGradient((int)highlightPos.x, (int)highlightPos.y, screenRadius * 0.28f, Color{ 255, 255, 255, 180 }, Color{ 255, 255, 255, 0 });
            DrawCircleGradient((int)highlightPos.x, (int)highlightPos.y, screenRadius * 0.12f, Color{ 255, 255, 255, 245 }, Color{ 255, 255, 255, 0 });
        }
    }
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
    Vector2 mouse = GetScaledMousePosition();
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
