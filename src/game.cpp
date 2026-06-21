#include "game.hpp"
#include "app.h"
#include "physics.hpp"
#include <raymath.h>
#include <cstdlib>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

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
    : table(540.0f, 390.0f, 900.0f, 450.0f, 20.25f, 22.5f),
      cue(70.0f),
      state(STATE_MAIN_MENU),
      mode(MODE_8BALL),
      shots(0),
      fouls(0),
      pocketedCount(0),
      isVictory(false),
      gameOverMessage(""),
      popupMessage(""),
      popupTimer(0.0f),
      score(0),
      highScore(0),
      comboStreak(1),
      snookerTarget(TARGET_RED),
      firstContactNumber(-1),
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
    ResetGame(MODE_8BALL);
    state = STATE_MAIN_MENU;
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
    
    // Load font from local resources asset for high-quality ball numbers and UI
    mainFont = LoadFontEx("resources/LiberationSans-Bold.ttf", 64, NULL, 0);
    bool useDefaultFallback = (mainFont.texture.id == 0);
    
    // 2. Generate procedurally textured images for all 23 balls and load them as Texture2D maps
    for (int i = 0; i < 23; ++i) {
        int w = 256;
        int h = 512;
        
        Color baseCol;
        if (i == 0) baseCol = Color{ 252, 250, 242, 255 }; // Cream Cue ball
        else if (i == 8) baseCol = Color{ 15, 15, 15, 255 }; // Deep Black 8-ball
        else if (i == 16) baseCol = Color{ 210, 35, 40, 255 }; // Snooker Red
        else if (i == 17) baseCol = Color{ 235, 195, 30, 255 }; // Snooker Yellow
        else if (i == 18) baseCol = Color{ 20, 115, 60, 255 };  // Snooker Green
        else if (i == 19) baseCol = Color{ 120, 75, 45, 255 };  // Snooker Brown
        else if (i == 20) baseCol = Color{ 25, 75, 160, 255 };  // Snooker Blue
        else if (i == 21) baseCol = Color{ 235, 120, 160, 255 }; // Snooker Pink
        else if (i == 22) baseCol = Color{ 15, 15, 15, 255 }; // Snooker Black
        else {
            // Striped balls start with white base, solid balls use the colored base
            if (i > 8 && i < 16) baseCol = WHITE;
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
        
        // Draw vertical colored stripe for striped pool balls (9 to 15)
        if (i > 8 && i < 16) {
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
        
        // Draw number plates (white circles) and the number text (only for pool balls 1 to 15)
        if (i > 0 && i < 16) { // Cue ball and Snooker balls do not have number plates
            // Draw dual white circles centered in both hemispheres
            ImageDrawCircle(&img, w * 0.5f, h * 0.25f, 42, WHITE);
            ImageDrawCircle(&img, w * 0.5f, h * 0.75f, 42, WHITE);
            
            char numStr[4];
            snprintf(numStr, sizeof(numStr), "%d", i);
            
            Font fontToUse = useDefaultFallback ? GetFontDefault() : mainFont;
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
        for (int i = 0; i < 23; ++i) {
            UnloadTexture(ballTextures[i]);
        }
        if (mainFont.texture.id != 0) {
            UnloadFont(mainFont);
        }
        modelsLoaded = false;
    }
}

void Game::SetupRack() {
    balls.clear();
    
    float ballRadius = (mode == MODE_SNOOKER) ? 7.06f : 10.125f;
    float centerY = table.top + table.height * 0.5f;
    
    if (mode == MODE_SNOOKER) {
        // Snooker setup:
        // 1. Cue ball (0) inside D area (slightly to the right and above center baulk)
        float baulkX = table.left + table.width * 0.206f;
        float D_radius = table.width * (11.5f / 140.5f);
        float pinkX = table.left + table.width * 0.75f;
        float blackX = table.right - table.width * (12.75f / 140.5f);
        
        balls.push_back(Ball({ table.left + table.width * 0.16f, centerY + 20.0f }, 0, ballRadius));
        
        // 2. Red balls: 15 balls with number = 16 (Red) in a triangle behind Pink
        float redStartX = pinkX + ballRadius * 2.0f + 2.0f; // Snug behind Pink
        
        float rowSpacing = ballRadius * 1.732f * 0.98f;
        float ballSpacing = ballRadius * 2.0f * 1.01f;
        
        for (int row = 0; row < 5; ++row) {
            float x = redStartX + row * rowSpacing;
            for (int col = 0; col <= row; ++col) {
                float y = centerY + (col - row / 2.0f) * ballSpacing;
                balls.push_back(Ball({ x, y }, 16, ballRadius));
            }
        }
        
        // 3. Colored balls:
        balls.push_back(Ball({ baulkX, centerY + D_radius }, 17, ballRadius)); // Yellow (17)
        balls.push_back(Ball({ baulkX, centerY - D_radius }, 18, ballRadius)); // Green (18)
        balls.push_back(Ball({ baulkX, centerY }, 19, ballRadius));           // Brown (19)
        balls.push_back(Ball({ table.left + table.width * 0.50f, centerY }, 20, ballRadius)); // Blue (20)
        balls.push_back(Ball({ pinkX, centerY }, 21, ballRadius));            // Pink (21)
        balls.push_back(Ball({ blackX, centerY }, 22, ballRadius));           // Black (22)
        
    } else {
        // Pool setup (Triangle rack of 15 standard pool balls 1-15)
        float startX = table.left + table.width * 0.75f;
        
        // Add cue ball (number 0) at the kitchen spot
        balls.push_back(Ball({ table.left + table.width * 0.25f, centerY }, 0, ballRadius));
        
        float rowSpacing = ballRadius * 1.732f * 0.98f;
        float ballSpacing = ballRadius * 2.0f * 1.01f;
        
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
}

void Game::ResetGame(GameMode selectedMode) {
    mode = selectedMode;
    
    // Re-initialize table geometry and pocket sizes for regulation accuracy
    if (mode == MODE_SNOOKER) {
        table = Table(540.0f, 390.0f, 960.0f, 480.0f, 11.6f, 14.3f);
    } else {
        table = Table(540.0f, 390.0f, 900.0f, 450.0f, 20.25f, 22.5f);
    }
    
    state = (mode == MODE_SNOOKER) ? STATE_FOUL_PLACEMENT : STATE_PLAYING;
    shots = 0;
    fouls = 0;
    pocketedCount = 0;
    isVictory = false;
    wasMoving = false;
    cueBallHitSomething = false;
    firstContactNumber = -1;
    score = 0;
    comboStreak = 1;
    snookerTarget = TARGET_RED;
    
    if (mode == MODE_SNOOKER) {
        popupMessage = "Snooker Mode Started";
    } else if (mode == MODE_8BALL) {
        popupMessage = "8-Ball Mode Started";
    } else {
        popupMessage = "Sandbox Mode Started";
    }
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
            // 3.1 Cushion Collisions (Wall bounces with tunneling prevention)
            for (auto& ball : balls) {
                if (ball.isPocketed || ball.isAnimatingPocket) continue;
                
                for (const auto& cushion : table.cushions) {
                    Vector2 closest = Physics::ClosestPointOnSegment(ball.position, cushion.p1, cushion.p2);
                    Vector2 delta = Vector2Subtract(ball.position, closest);
                    float dist = Vector2Length(delta);
                    
                    // Determine inward normal and overlap
                    Vector2 normal = Vector2Zero();
                    float overlap = 0.0f;
                    bool collided = false;
                    
                    if (std::abs(cushion.p1.y - cushion.p2.y) < 1.0f) {
                        // Horizontal cushion
                        if (std::abs(cushion.p1.y - table.top) < 1.0f) {
                            // Top cushion: inward is DOWN (+Y)
                            normal = { 0.0f, 1.0f };
                            overlap = ball.radius - (ball.position.y - table.top);
                        } else {
                            // Bottom cushion: inward is UP (-Y)
                            normal = { 0.0f, -1.0f };
                            overlap = ball.radius - (table.bottom - ball.position.y);
                        }
                        
                        // Check if ball is horizontally within the cushion segment ends
                        float minX = std::min(cushion.p1.x, cushion.p2.x);
                        float maxX = std::max(cushion.p1.x, cushion.p2.x);
                        if (ball.position.x >= minX - ball.radius && ball.position.x <= maxX + ball.radius) {
                            collided = (overlap > 0.0f);
                        }
                    } else {
                        // Vertical cushion
                        if (std::abs(cushion.p1.x - table.left) < 1.0f) {
                            // Left cushion: inward is RIGHT (+X)
                            normal = { 1.0f, 0.0f };
                            overlap = ball.radius - (ball.position.x - table.left);
                        } else {
                            // Right cushion: inward is LEFT (-X)
                            normal = { -1.0f, 0.0f };
                            overlap = ball.radius - (table.right - ball.position.x);
                        }
                        
                        // Check if ball is vertically within the cushion segment ends
                        float minY = std::min(cushion.p1.y, cushion.p2.y);
                        float maxY = std::max(cushion.p1.y, cushion.p2.y);
                        if (ball.position.y >= minY - ball.radius && ball.position.y <= maxY + ball.radius) {
                            collided = (overlap > 0.0f);
                        }
                    }
                    
                    if (collided) {
                        // Push ball back inside the table playing area
                        ball.position = Vector2Add(ball.position, Vector2Scale(normal, overlap));
                        
                        // Bounce response
                        float vn = Vector2DotProduct(ball.velocity, normal);
                        if (vn < 0.0f) {
                            ball.velocity = Vector2Subtract(ball.velocity, Vector2Scale(normal, (1.0f + cushionElasticity) * vn));
                            
                            // Play thud audio (only on first iteration to avoid duplicate clips)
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
                            if (firstContactNumber == -1) {
                                firstContactNumber = (i == 0) ? balls[j].number : balls[i].number;
                            }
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
        
        // 3.3 Strict Table rail boundary clamping as a final safety check (prevents any possibility of balls escaping the table window)
        for (auto& ball : balls) {
            if (ball.isPocketed || ball.isAnimatingPocket) continue;
            
            float r = ball.radius;
            // Wood rail boundaries (felt boundaries plus rails)
            float limitLeft = table.left - 20.0f;
            float limitRight = table.right + 20.0f;
            float limitTop = table.top - 20.0f;
            float limitBottom = table.bottom + 20.0f;
            
            if (ball.position.x < limitLeft + r) {
                ball.position.x = limitLeft + r;
                if (ball.velocity.x < 0.0f) ball.velocity.x = -ball.velocity.x * 0.5f;
            } else if (ball.position.x > limitRight - r) {
                ball.position.x = limitRight - r;
                if (ball.velocity.x > 0.0f) ball.velocity.x = -ball.velocity.x * 0.5f;
            }
            
            if (ball.position.y < limitTop + r) {
                ball.position.y = limitTop + r;
                if (ball.velocity.y < 0.0f) ball.velocity.y = -ball.velocity.y * 0.5f;
            } else if (ball.position.y > limitBottom - r) {
                ball.position.y = limitBottom - r;
                if (ball.velocity.y > 0.0f) ball.velocity.y = -ball.velocity.y * 0.5f;
            }
        }
        
        // 4. Pockets Overlap Check
        for (auto& ball : balls) {
            if (ball.isPocketed || ball.isAnimatingPocket) continue;
            
            for (const auto& pocket : table.pockets) {
                float dist = Vector2Distance(ball.position, pocket.position);
                // Sink threshold slightly inset (0.85 for snooker to simulate tight curved entries, 0.92 for pool)
                float threshold = (mode == MODE_SNOOKER) ? 0.85f : 0.92f;
                if (dist < pocket.radius * threshold) {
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

static int GetSnookerBallValue(int num) {
    if (num == 16) return 1; // Red
    if (num == 17) return 2; // Yellow
    if (num == 18) return 3; // Green
    if (num == 19) return 4; // Brown
    if (num == 20) return 5; // Blue
    if (num == 21) return 6; // Pink
    if (num == 22) return 7; // Black
    return 0;
}

static int GetSnookerTargetBallNumber(SnookerTarget target) {
    switch (target) {
        case TARGET_YELLOW_SEQ: return 17;
        case TARGET_GREEN_SEQ:  return 18;
        case TARGET_BROWN_SEQ:  return 19;
        case TARGET_BLUE_SEQ:   return 20;
        case TARGET_PINK_SEQ:   return 21;
        case TARGET_BLACK_SEQ:  return 22;
        default: return -1;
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
    
    if (mode == MODE_SNOOKER) {
        auto countRemainingReds = [this]() {
            int count = 0;
            for (const auto& b : balls) {
                if (b.number == 16 && !b.isPocketed) {
                    count++;
                }
            }
            return count;
        };

        // 1. Classify pocketed balls
        int redsPocketed = 0;
        int colorsPocketed = 0;
        std::vector<int> pocketedColorNums;
        for (auto& b : balls) {
            if (b.pocketedThisTurn) {
                if (b.number == 16) {
                    redsPocketed++;
                } else if (b.number >= 17 && b.number <= 22) {
                    colorsPocketed++;
                    pocketedColorNums.push_back(b.number);
                }
            }
        }
        
        // 2. Identify sequential target ball number (if sequential)
        int seqTargetBallNum = -1;
        if (snookerTarget >= TARGET_YELLOW_SEQ && snookerTarget <= TARGET_BLACK_SEQ) {
            seqTargetBallNum = GetSnookerTargetBallNumber(snookerTarget);
        }
        
        // 3. Determine if a foul occurred
        bool foulOccurred = false;
        const char* foulReason = nullptr;
        
        if (scratch) {
            foulOccurred = true;
            foulReason = "Scratch! Cue ball pocketed.";
        } else if (firstContactNumber == -1) {
            foulOccurred = true;
            foulReason = "Cue ball missed all balls.";
        } else {
            // Check first contact
            if (snookerTarget == TARGET_RED) {
                if (firstContactNumber != 16) {
                    foulOccurred = true;
                    foulReason = "Hit a color first (targeting RED).";
                }
            } else if (snookerTarget == TARGET_COLOR) {
                if (firstContactNumber < 17 || firstContactNumber > 22) {
                    foulOccurred = true;
                    foulReason = "Hit a red first (targeting COLOR).";
                }
            } else {
                // Sequential colors
                if (firstContactNumber != seqTargetBallNum) {
                    foulOccurred = true;
                    switch (seqTargetBallNum) {
                        case 17: foulReason = "Hit wrong ball first (targeting YELLOW)."; break;
                        case 18: foulReason = "Hit wrong ball first (targeting GREEN)."; break;
                        case 19: foulReason = "Hit wrong ball first (targeting BROWN)."; break;
                        case 20: foulReason = "Hit wrong ball first (targeting BLUE)."; break;
                        case 21: foulReason = "Hit wrong ball first (targeting PINK)."; break;
                        case 22: foulReason = "Hit wrong ball first (targeting BLACK)."; break;
                    }
                }
            }
            
            // Check pocketed balls if not already a foul
            if (!foulOccurred) {
                if (snookerTarget == TARGET_RED) {
                    if (colorsPocketed > 0) {
                        foulOccurred = true;
                        foulReason = "Pocketed a color ball (targeting RED).";
                    }
                } else if (snookerTarget == TARGET_COLOR) {
                    if (redsPocketed > 0) {
                        foulOccurred = true;
                        foulReason = "Pocketed a red ball (targeting COLOR).";
                    } else if (colorsPocketed > 1) {
                        foulOccurred = true;
                        foulReason = "Pocketed multiple colors.";
                    } else if (colorsPocketed == 1 && pocketedColorNums[0] != firstContactNumber) {
                        foulOccurred = true;
                        foulReason = "Pocketed color other than first contacted.";
                    }
                } else {
                    // Sequential colors
                    if (redsPocketed > 0) {
                        foulOccurred = true;
                        foulReason = "Pocketed a red ball.";
                    } else if (colorsPocketed > 1) {
                        foulOccurred = true;
                        foulReason = "Pocketed multiple balls.";
                    } else if (colorsPocketed == 1 && pocketedColorNums[0] != seqTargetBallNum) {
                        foulOccurred = true;
                        foulReason = "Pocketed wrong ball.";
                    }
                }
            }
        }
        
        // 4. Score and target transitions
        if (foulOccurred) {
            // Calculate penalty: max of 4, target ball value, hit ball value, pocketed ball values
            int penalty = 4;
            int targetVal = 1;
            if (snookerTarget == TARGET_COLOR) {
                int hitVal = GetSnookerBallValue(firstContactNumber);
                if (hitVal > targetVal) targetVal = hitVal;
            } else if (snookerTarget >= TARGET_YELLOW_SEQ && snookerTarget <= TARGET_BLACK_SEQ) {
                targetVal = GetSnookerBallValue(seqTargetBallNum);
            }
            if (targetVal > penalty) penalty = targetVal;
            
            int hitVal = GetSnookerBallValue(firstContactNumber);
            if (hitVal > penalty) penalty = hitVal;
            
            for (int num : pocketedColorNums) {
                int pVal = GetSnookerBallValue(num);
                if (pVal > penalty) penalty = pVal;
            }
            
            score -= penalty;
            fouls++;
            comboStreak = 1;
            
            // Spot back pocketed color balls
            for (auto& b : balls) {
                if (b.number >= 17 && b.number <= 22 && b.pocketedThisTurn) {
                    SpotSnookerBall(b);
                }
            }
            
            // Reset cue ball if pocketed
            if (scratch) {
                state = STATE_FOUL_PLACEMENT;
                balls[0].Reset({ table.left + table.width * 0.20f, table.top + table.height * 0.5f + 25.0f });
            }
            
            // Apply target transitions after foul
            if (countRemainingReds() == 0) {
                if (snookerTarget == TARGET_RED || snookerTarget == TARGET_COLOR) {
                    snookerTarget = TARGET_YELLOW_SEQ;
                }
            } else {
                if (snookerTarget == TARGET_COLOR) {
                    snookerTarget = TARGET_RED;
                }
            }
            
            // Setup popup alert
            static char popupBuf[128];
            snprintf(popupBuf, sizeof(popupBuf), "FOUL: %s Penalty -%d. Streak reset.", foulReason, penalty);
            popupMessage = popupBuf;
            popupTimer = 3.0f;
            
        } else {
            // Successful turn evaluation
            bool pocketedAnyTarget = false;
            int pointsEarned = 0;
            
            if (snookerTarget == TARGET_RED) {
                if (redsPocketed > 0) {
                    pocketedAnyTarget = true;
                    pointsEarned = redsPocketed * 1 * comboStreak;
                    score += pointsEarned;
                    comboStreak++;
                    snookerTarget = TARGET_COLOR;
                }
            } else if (snookerTarget == TARGET_COLOR) {
                if (colorsPocketed == 1) {
                    pocketedAnyTarget = true;
                    int colorNum = pocketedColorNums[0];
                    pointsEarned = GetSnookerBallValue(colorNum) * comboStreak;
                    score += pointsEarned;
                    comboStreak++;
                    
                    // Spot back the pocketed color ball
                    for (auto& b : balls) {
                        if (b.number == colorNum && b.pocketedThisTurn) {
                            SpotSnookerBall(b);
                            break;
                        }
                    }
                    
                    if (countRemainingReds() == 0) {
                        snookerTarget = TARGET_YELLOW_SEQ;
                    } else {
                        snookerTarget = TARGET_RED;
                    }
                }
            } else {
                // Sequential color targets
                if (colorsPocketed == 1 && pocketedColorNums[0] == seqTargetBallNum) {
                    pocketedAnyTarget = true;
                    pointsEarned = GetSnookerBallValue(seqTargetBallNum) * comboStreak;
                    score += pointsEarned;
                    comboStreak++;
                    
                    // Ball remains pocketed (do not spot back)
                    // Advance sequence target
                    if (snookerTarget == TARGET_YELLOW_SEQ) snookerTarget = TARGET_GREEN_SEQ;
                    else if (snookerTarget == TARGET_GREEN_SEQ) snookerTarget = TARGET_BROWN_SEQ;
                    else if (snookerTarget == TARGET_BROWN_SEQ) snookerTarget = TARGET_BLUE_SEQ;
                    else if (snookerTarget == TARGET_BLUE_SEQ) snookerTarget = TARGET_PINK_SEQ;
                    else if (snookerTarget == TARGET_PINK_SEQ) snookerTarget = TARGET_BLACK_SEQ;
                    else if (snookerTarget == TARGET_BLACK_SEQ) {
                        // Game Over: Clear all balls!
                        state = STATE_GAME_END;
                        isVictory = true;
                        gameOverMessage = "VICTORY: Snooker Table Cleared!";
                    }
                }
            }
            
            if (pocketedAnyTarget) {
                if (score > highScore) {
                    highScore = score;
                }
                
                static char popupBuf[128];
                if (state == STATE_GAME_END) {
                    snprintf(popupBuf, sizeof(popupBuf), "Final Color Sunk! +%d pts", pointsEarned);
                } else {
                    if (comboStreak > 2) {
                        snprintf(popupBuf, sizeof(popupBuf), "+%d pts (Streak x%d!)", pointsEarned, comboStreak - 1);
                    } else {
                        snprintf(popupBuf, sizeof(popupBuf), "+%d pts", pointsEarned);
                    }
                }
                popupMessage = popupBuf;
                popupTimer = 2.0f;
            } else {
                // Safety shot: pocketed nothing.
                comboStreak = 1;
                
                // If targeting color (after pocketing a red) but pocketed nothing, transition back to RED.
                if (snookerTarget == TARGET_COLOR) {
                    if (countRemainingReds() == 0) {
                        snookerTarget = TARGET_YELLOW_SEQ;
                    } else {
                        snookerTarget = TARGET_RED;
                    }
                } else if (snookerTarget == TARGET_RED && countRemainingReds() == 0) {
                    snookerTarget = TARGET_YELLOW_SEQ;
                }
            }
        }
        
        // Count pocketed object balls for display
        int count = 0;
        for (const auto& b : balls) {
            if (b.number != 0 && b.isPocketed) count++;
        }
        pocketedCount = count;
        
        return;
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
                state = STATE_GAME_END;
                isVictory = false;
                gameOverMessage = "DEFEAT: 8-Ball pocketed too early!";
            } else {
                if (scratch) {
                    // Pocketed 8-ball but scratched: also a loss in standard pool rules
                    state = STATE_GAME_END;
                    isVictory = false;
                    gameOverMessage = "DEFEAT: Pocketed 8-ball, but scratched!";
                } else {
                    // Win: 8-ball sunk last
                    state = STATE_GAME_END;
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
            float startX = (mode == MODE_SNOOKER) ? (table.left + table.width * 0.16f) : (table.left + table.width * 0.25f);
            balls[0].Reset({ startX, table.top + table.height * 0.5f });
        } else if (!cueBallHitSomething) {
            fouls++;
            state = STATE_FOUL_PLACEMENT;
            popupMessage = "FOUL: Cue ball hit nothing.";
            popupTimer = 2.5f;
        }
    } else {
        // PRACTICE MODE (Sandbox: no rules, just respawn key elements)
        if (scratch) {
            float startX = (mode == MODE_SNOOKER) ? (table.left + table.width * 0.16f) : (table.left + table.width * 0.25f);
            balls[0].Reset({ startX, table.top + table.height * 0.5f });
            popupMessage = "Scratch (Respawned)";
            popupTimer = 1.5f;
        }
        if (eightBallPocketed) {
            // Respawn 8-ball at foot spot
            for (auto& b : balls) {
                if (b.number == 8) {
                    b.Reset({ table.left + table.width * 0.75f, table.top + table.height * 0.5f });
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
    firstContactNumber = -1;
    for (auto& b : balls) {
        b.pocketedThisTurn = false;
    }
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
    
    Vector2 mouse = GetScaledMousePosition(state == STATE_MAIN_MENU);
    
    if (state == STATE_MAIN_MENU) {
        Rectangle poolCard = { 180, 260, 320, 280 };
        Rectangle snookerCard = { 580, 260, 320, 280 };
        
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            if (CheckCollisionPointRec(mouse, poolCard)) {
                if (audioInitialized) PlaySound(pocketSound);
                ResetGame(MODE_8BALL);
                return;
            }
            if (CheckCollisionPointRec(mouse, snookerCard)) {
                if (audioInitialized) PlaySound(pocketSound);
                ResetGame(MODE_SNOOKER);
                return;
            }
        }
        return;
    }
    
    if (state == STATE_GAME_END) {
        Rectangle playAgainBtn = { 360, 450, 160, 45 };
        Rectangle mainMenuBtn = { 560, 450, 160, 45 };
        
        if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
            if (CheckCollisionPointRec(mouse, playAgainBtn)) {
                if (audioInitialized) PlaySound(pocketSound);
                ResetGame(mode);
                return;
            }
            if (CheckCollisionPointRec(mouse, mainMenuBtn)) {
                if (audioInitialized) PlaySound(thudSound);
                state = STATE_MAIN_MENU;
                return;
            }
        }
        
        if (IsKeyPressed(KEY_SPACE)) {
            if (audioInitialized) PlaySound(pocketSound);
            ResetGame(mode);
            return;
        }
        if (IsKeyPressed(KEY_ESCAPE)) {
            if (audioInitialized) PlaySound(thudSound);
            state = STATE_MAIN_MENU;
            return;
        }
        return;
    }
    
    // Gameplay (STATE_PLAYING or STATE_FOUL_PLACEMENT)
    Rectangle restartBtn = { 800, 28, 120, 40 };
    Rectangle quitBtn = { 940, 28, 110, 40 };
    
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        if (CheckCollisionPointRec(mouse, restartBtn)) {
            if (audioInitialized) PlaySound(pocketSound);
            ResetGame(mode);
            return;
        }
        if (CheckCollisionPointRec(mouse, quitBtn)) {
            if (audioInitialized) PlaySound(thudSound);
            state = STATE_MAIN_MENU;
            return;
        }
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
        
        if (mode == MODE_SNOOKER) {
            // Snooker: cue ball in hand must be placed inside or on the D.
            // D is centered at (baulkX, centerY) with radius D_radius.
            // In Snooker, the D is the semi-circle behind/to the left of the baulk line (x <= baulkX).
            float baulkX = table.left + table.width * 0.206f;
            float centerY = table.top + table.height * 0.5f;
            float D_radius = table.width * (11.5f / 140.5f);
            
            if (pos.x > baulkX) pos.x = baulkX;
            
            Vector2 centerD = { baulkX, centerY };
            float dist = Vector2Distance(pos, centerD);
            if (dist > D_radius) {
                Vector2 dir = Vector2Normalize(Vector2Subtract(pos, centerD));
                pos = Vector2Add(centerD, Vector2Scale(dir, D_radius));
            }
            // Clamp to table limits just in case
            pos.x = std::max(table.left + r, std::min(pos.x, table.right - r));
            pos.y = std::max(table.top + r, std::min(pos.y, table.bottom - r));
        } else {
            // Clamp to felt boundaries
            pos.x = std::max(table.left + r, std::min(pos.x, table.right - r));
            pos.y = std::max(table.top + r, std::min(pos.y, table.bottom - r));
        }
        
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

void Game::DrawGameplay() const {
    // 1. Draw 2D felt, cushions, and rails
    ClearBackground(Color{ 10, 15, 22, 255 });
    table.Draw(mode == MODE_SNOOKER);
    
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
            DrawCircleGradient((int)centerScreen.x, (int)centerScreen.y, screenRadius * 1.02f, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 85 });
            
            // B. High-gloss specular highlight spot
            Vector2 highlightPos = { centerScreen.x - screenRadius * 0.32f, centerScreen.y - screenRadius * 0.32f };
            DrawCircleGradient((int)highlightPos.x, (int)highlightPos.y, screenRadius * 0.28f, Color{ 255, 255, 255, 180 }, Color{ 255, 255, 255, 0 });
            DrawCircleGradient((int)highlightPos.x, (int)highlightPos.y, screenRadius * 0.12f, Color{ 255, 255, 255, 245 }, Color{ 255, 255, 255, 0 });
        }
    }
    
    // Draw 2D Overlay HUD (Scoreboard and panels)
    DrawRectangle(0, 0, 1080, 100, Color{ 14, 22, 34, 230 });
    DrawLine(0, 100, 1080, 100, Color{ 36, 60, 96, 255 });
    
    // Header texts
    DrawText("CHAMPIONSHIP BILLIARDS", 30, 20, 22, Color{ 230, 240, 255, 255 });
    
    const char* modeText = "FREE PLAY SANDBOX";
    if (mode == MODE_8BALL) modeText = "SOLO 8-BALL PRACTICE";
    else if (mode == MODE_SNOOKER) modeText = "OFFICIAL SNOOKER MODE";
    DrawText(modeText, 30, 48, 11, Color{ 120, 150, 185, 255 });
    
    // Remaining Active Balls Tray (HUD)
    float trayStartX = 30.0f;
    float trayY = 78.0f;
    if (mode == MODE_SNOOKER) {
        DrawText("Remaining Balls:", trayStartX, trayY - 14.0f, 9, Color{ 100, 120, 145, 255 });
        
        auto countRemainingReds = [this]() {
            int count = 0;
            for (const auto& b : balls) {
                if (b.number == 16 && !b.isPocketed) {
                    count++;
                }
            }
            return count;
        };
        
        int remainingReds = countRemainingReds();
        for (int i = 0; i < 15; ++i) {
            float ballX = trayStartX + i * 14.0f;
            Color col = (i < remainingReds) ? Color{ 210, 35, 40, 255 } : Color{ 30, 42, 54, 255 };
            DrawCircle(ballX, trayY, 5.0f, col);
        }
        
        float colorStartX = trayStartX + 15 * 14.0f + 10.0f;
        int colorNums[] = { 17, 18, 19, 20, 21, 22 };
        for (int i = 0; i < 6; ++i) {
            float ballX = colorStartX + i * 14.0f;
            int num = colorNums[i];
            
            bool pocketed = true;
            Color ballCol = WHITE;
            for (const auto& b : balls) {
                if (b.number == num) {
                    pocketed = b.isPocketed;
                    ballCol = b.color;
                    break;
                }
            }
            
            Color drawCol = pocketed ? Color{ 30, 42, 54, 255 } : ballCol;
            DrawCircle(ballX, trayY, 5.0f, drawCol);
        }
    } else {
        DrawText("Remaining Balls:", trayStartX, trayY - 14.0f, 9, Color{ 100, 120, 145, 255 });
        for (int i = 1; i <= 15; ++i) {
            float ballX = trayStartX + (i - 1) * 16.0f;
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
                if (i > 8) {
                    DrawCircle(ballX, trayY, 1.8f, WHITE);
                }
            }
        }
    }
    
    // Stats Columns
    int statsCol1 = 390;
    int statsCol2 = 470;
    int statsCol3 = 550;
    int statsCol4 = 630;
    int statsCol5 = 710;
    
    DrawText("SHOTS", statsCol1, 22, 10, Color{ 100, 120, 145, 255 });
    char shotStr[10];
    snprintf(shotStr, sizeof(shotStr), "%02d", shots);
    DrawText(shotStr, statsCol1, 36, 26, Color{ 230, 240, 255, 255 });
    
    DrawText("FOULS", statsCol2, 22, 10, Color{ 100, 120, 145, 255 });
    char foulStr[10];
    snprintf(foulStr, sizeof(foulStr), "%02d", fouls);
    DrawText(foulStr, statsCol2, 36, 26, (fouls > 0) ? Color{ 230, 100, 100, 255 } : Color{ 230, 240, 255, 255 });
    
    if (mode == MODE_SNOOKER) {
        DrawText("SCORE", statsCol3, 22, 10, Color{ 100, 120, 145, 255 });
        char scoreStr[16];
        snprintf(scoreStr, sizeof(scoreStr), "%d", score);
        DrawText(scoreStr, statsCol3, 36, 26, Color{ 110, 210, 130, 255 });
        
        DrawText("STREAK", statsCol4, 22, 10, Color{ 100, 120, 145, 255 });
        char streakStr[10];
        snprintf(streakStr, sizeof(streakStr), "x%d", comboStreak);
        DrawText(streakStr, statsCol4, 36, 26, (comboStreak > 1) ? Color{ 235, 195, 30, 255 } : Color{ 230, 240, 255, 255 });
        
        DrawText("BEST", statsCol5, 22, 10, Color{ 100, 120, 145, 255 });
        char bestStr[16];
        snprintf(bestStr, sizeof(bestStr), "%d", highScore);
        DrawText(bestStr, statsCol5, 36, 26, Color{ 160, 185, 215, 255 });
    } else {
        DrawText("SUNK", statsCol3, 22, 10, Color{ 100, 120, 145, 255 });
        char sunkStr[10];
        snprintf(sunkStr, sizeof(sunkStr), "%02d/15", pocketedCount);
        DrawText(sunkStr, statsCol3, 36, 26, Color{ 110, 210, 130, 255 });
    }
    
    // Draw Buttons
    Vector2 mouse = GetScaledMousePosition(false);
    Rectangle restartBtn = { 800, 28, 120, 40 };
    Rectangle quitBtn = { 940, 28, 110, 40 };
    
    bool hoverRestart = CheckCollisionPointRec(mouse, restartBtn);
    bool hoverQuit = CheckCollisionPointRec(mouse, quitBtn);
    
    DrawRectangleRounded(restartBtn, 0.22f, 4, hoverRestart ? Color{ 36, 60, 96, 255 } : Color{ 22, 36, 56, 255 });
    DrawRectangleRoundedLines(restartBtn, 0.22f, 4, Color{ 48, 80, 128, 255 });
    int labelW = MeasureText("RESTART", 11);
    DrawText("RESTART", restartBtn.x + (restartBtn.width - labelW) / 2, 42, 11, Color{ 210, 230, 255, 255 });
    
    DrawRectangleRounded(quitBtn, 0.22f, 4, hoverQuit ? Color{ 36, 60, 96, 255 } : Color{ 22, 36, 56, 255 });
    DrawRectangleRoundedLines(quitBtn, 0.22f, 4, Color{ 48, 80, 128, 255 });
    int labelW2 = MeasureText("QUIT TO MENU", 11);
    DrawText("QUIT TO MENU", quitBtn.x + (quitBtn.width - labelW2) / 2, 42, 11, Color{ 210, 230, 255, 255 });
    
    // Power indicator
    if (state == STATE_PLAYING && cue.isAiming) {
        float powerVal = cue.pullDistance / cue.maxPullDistance;
        float barWidth = 280.0f;
        float fillWidth = powerVal * barWidth;
        float barX = table.left;
        float barY = table.bottom + 26.0f;
        DrawText("POWER", barX, barY - 14.0f, 9, Color{ 100, 120, 145, 255 });
        DrawRectangle(barX, barY, barWidth, 10, Color{ 22, 32, 48, 255 });
        DrawRectangleLines(barX - 1, barY - 1, barWidth + 2, 12, Color{ 48, 80, 128, 255 });
        Color startCol = Color{ 40, 180, 220, 255 };
        Color endCol = Color{ 230, 60, 60, 255 };
        if (fillWidth > 0.0f) {
            DrawRectangleGradientH(barX, barY, fillWidth, 10, startCol, endCol);
        }
    }
    
    // Placement / Target overlays
    if (state == STATE_FOUL_PLACEMENT) {
        const char* inst = "";
        if (mode == MODE_SNOOKER) {
            inst = (shots == 0 && fouls == 0)
                ? "BALL IN HAND: Drag & Left-Click to place Cue Ball within the D (cannot overlap balls)"
                : "FOUL PLACEMENT: Drag & Left-Click to place Cue Ball within the D (cannot overlap balls)";
        } else {
            inst = "FOUL PLACEMENT: Drag & Left-Click to place Cue Ball anywhere on felt (cannot overlap balls)";
        }
        int w = MeasureText(inst, 12);
        DrawRectangleRounded(Rectangle{ 540.0f - w / 2.0f - 15.0f, table.bottom + 22.0f, w + 30.0f, 24.0f }, 0.25f, 4, Color{ 14, 22, 34, 220 });
        DrawRectangleRoundedLines(Rectangle{ 540.0f - w / 2.0f - 15.0f, table.bottom + 22.0f, w + 30.0f, 24.0f }, 0.25f, 4, Color{ 48, 80, 128, 150 });
        DrawText(inst, 540 - w / 2, table.bottom + 28, 12, Color{ 235, 195, 30, 255 });
    } else if (mode == MODE_SNOOKER && state == STATE_PLAYING && !wasMoving) {
        const char* targetStr = "Target: RED";
        Color targetColor = Color{ 210, 35, 40, 255 };
        switch (snookerTarget) {
            case TARGET_RED:
                targetStr = "Target: RED (1 pt)";
                targetColor = Color{ 210, 35, 40, 255 };
                break;
            case TARGET_COLOR:
                targetStr = "Target: ANY COLOR (Yellow-2, Green-3, Brown-4, Blue-5, Pink-6, Black-7)";
                targetColor = Color{ 235, 195, 30, 255 };
                break;
            case TARGET_YELLOW_SEQ:
                targetStr = "Target: YELLOW (2 pts)";
                targetColor = Color{ 235, 195, 30, 255 };
                break;
            case TARGET_GREEN_SEQ:
                targetStr = "Target: GREEN (3 pts)";
                targetColor = Color{ 20, 115, 60, 255 };
                break;
            case TARGET_BROWN_SEQ:
                targetStr = "Target: BROWN (4 pts)";
                targetColor = Color{ 150, 100, 65, 255 };
                break;
            case TARGET_BLUE_SEQ:
                targetStr = "Target: BLUE (5 pts)";
                targetColor = Color{ 40, 120, 230, 255 };
                break;
            case TARGET_PINK_SEQ:
                targetStr = "Target: PINK (6 pts)";
                targetColor = Color{ 235, 120, 160, 255 };
                break;
            case TARGET_BLACK_SEQ:
                targetStr = "Target: BLACK (7 pts)";
                targetColor = Color{ 160, 160, 160, 255 };
                break;
        }
        int w = MeasureText(targetStr, 12);
        DrawRectangleRounded(Rectangle{ 540.0f - w / 2.0f - 15.0f, table.bottom + 22.0f, w + 30.0f, 24.0f }, 0.25f, 4, Color{ 14, 22, 34, 220 });
        DrawRectangleRoundedLines(Rectangle{ 540.0f - w / 2.0f - 15.0f, table.bottom + 22.0f, w + 30.0f, 24.0f }, 0.25f, 4, Color{ 48, 80, 128, 150 });
        DrawText(targetStr, 540 - w / 2, table.bottom + 28, 12, targetColor);
    }
    
    // Popup message overlays
    if (popupTimer > 0.0f && popupMessage != nullptr) {
        float alpha = std::min(1.0f, popupTimer / 0.5f);
        int w = MeasureText(popupMessage, 12);
        Color bg = Color{ 14, 22, 34, (unsigned char)(220 * alpha) };
        Color txt = Color{ 230, 240, 255, (unsigned char)(255 * alpha) };
        DrawRectangleRounded(Rectangle{ 540.0f - w / 2.0f - 15.0f, 650.0f, w + 30.0f, 28.0f }, 0.25f, 4, bg);
        DrawRectangleRoundedLines(Rectangle{ 540.0f - w / 2.0f - 15.0f, 650.0f, w + 30.0f, 28.0f }, 0.25f, 4, Color{ 48, 80, 128, (unsigned char)(150 * alpha) });
        DrawText(popupMessage, 540 - w / 2, 658, 12, txt);
    }
}

static void DrawTextWrapped(Font font, const char* text, Rectangle rec, float fontSize, float spacing, Color color) {
    std::string textStr = text;
    std::vector<std::string> words;
    size_t start = 0;
    while (true) {
        size_t space = textStr.find(' ', start);
        if (space == std::string::npos) {
            words.push_back(textStr.substr(start));
            break;
        }
        words.push_back(textStr.substr(start, space - start));
        start = space + 1;
    }
    
    std::string currentLine = "";
    float yOffset = 0.0f;
    for (const auto& word : words) {
        std::string testLine = currentLine.empty() ? word : (currentLine + " " + word);
        Vector2 testSize = MeasureTextEx(font, testLine.c_str(), fontSize, spacing);
        if (testSize.x > rec.width && !currentLine.empty()) {
            DrawTextEx(font, currentLine.c_str(), Vector2{ rec.x, rec.y + yOffset }, fontSize, spacing, color);
            yOffset += fontSize + 4.0f;
            currentLine = word;
        } else {
            currentLine = testLine;
        }
    }
    if (!currentLine.empty()) {
        DrawTextEx(font, currentLine.c_str(), Vector2{ rec.x, rec.y + yOffset }, fontSize, spacing, color);
    }
}

void Game::DrawMainMenu() const {
    // 1. Draw 2D felt, cushions, and rails for the background
    ClearBackground(Color{ 10, 15, 22, 255 });
    table.Draw(false);
    
    // 2. Draw 3D balls in the background
    BeginMode3D(camera);
    for (size_t i = 0; i < balls.size(); ++i) {
        if (balls[i].isPocketed) continue;
        float currentRadius = balls[i].radius * balls[i].pocketingScale;
        Vector3 pos3D = Vector3{ balls[i].position.x, currentRadius, balls[i].position.y };
        
        // Shadow
        Vector3 shadowPos = { balls[i].position.x, 0.05f, balls[i].position.y };
        DrawBillboard(camera, shadowTex, shadowPos, currentRadius * 2.3f, WHITE);
        
        // textured sphere
        ballModel.materials[0].maps[MATERIAL_MAP_ALBEDO].texture = ballTextures[balls[i].number];
        Vector3 rotAxis;
        float rotAngle;
        QuaternionToAxisAngle(balls[i].orientation, &rotAxis, &rotAngle);
        DrawModelEx(ballModel, pos3D, rotAxis, rotAngle * RAD2DEG, Vector3{ currentRadius, currentRadius, currentRadius }, WHITE);
    }
    EndMode3D();
    
    // 3. Volumetric shading & specular highlight overlays
    for (size_t i = 0; i < balls.size(); ++i) {
        const auto& ball = balls[i];
        if (ball.isPocketed) continue;
        float currentRadius = ball.radius * ball.pocketingScale;
        Vector3 center3D = { ball.position.x, currentRadius, ball.position.y };
        Vector3 edge3D = { ball.position.x, currentRadius + currentRadius, ball.position.y };
        Vector2 centerScreen = GetWorldToScreen(center3D, camera);
        Vector2 edgeScreen = GetWorldToScreen(edge3D, camera);
        float screenRadius = Vector2Distance(centerScreen, edgeScreen);
        
        if (screenRadius > 2.0f && centerScreen.x >= 0 && centerScreen.x <= 1080 && centerScreen.y >= 0 && centerScreen.y <= 720) {
            DrawCircleGradient((int)centerScreen.x, (int)centerScreen.y, screenRadius * 1.02f, Color{ 0, 0, 0, 0 }, Color{ 0, 0, 0, 85 });
            Vector2 highlightPos = { centerScreen.x - screenRadius * 0.32f, centerScreen.y - screenRadius * 0.32f };
            DrawCircleGradient((int)highlightPos.x, (int)highlightPos.y, screenRadius * 0.28f, Color{ 255, 255, 255, 180 }, Color{ 255, 255, 255, 0 });
            DrawCircleGradient((int)highlightPos.x, (int)highlightPos.y, screenRadius * 0.12f, Color{ 255, 255, 255, 245 }, Color{ 255, 255, 255, 0 });
        }
    }
    
    // 4. Dark translucent overlay
    DrawRectangle(0, 0, 1080, 720, Color{ 8, 14, 22, 195 });
    
    // Font configuration
    Font fontToUse = (mainFont.texture.id == 0) ? GetFontDefault() : mainFont;
    float spacing = (mainFont.texture.id == 0) ? 2.0f : 1.0f;
    
    // 5. Title
    const char* titleText = "CHAMPIONSHIP BILLIARDS";
    float titleFontSize = 54.0f;
    Vector2 titleDim = MeasureTextEx(fontToUse, titleText, titleFontSize, spacing * 2.0f);
    Vector2 titlePos = { 540.0f - titleDim.x * 0.5f, 100.0f };
    DrawTextEx(fontToUse, titleText, Vector2{ titlePos.x + 3, titlePos.y + 3 }, titleFontSize, spacing * 2.0f, Color{ 2, 4, 8, 200 });
    DrawTextEx(fontToUse, titleText, titlePos, titleFontSize, spacing * 2.0f, Color{ 230, 240, 255, 255 });
    
    const char* subtitleText = "Select Game Mode to Start";
    float subtitleSize = 18.0f;
    Vector2 subDim = MeasureTextEx(fontToUse, subtitleText, subtitleSize, spacing);
    DrawTextEx(fontToUse, subtitleText, Vector2{ 540.0f - subDim.x * 0.5f, 165.0f }, subtitleSize, spacing, Color{ 120, 150, 185, 255 });
    
    // 6. Mode Cards
    Vector2 mouse = GetScaledMousePosition(true);
    Rectangle poolCard = { 180, 260, 320, 280 };
    bool hoverPool = CheckCollisionPointRec(mouse, poolCard);
    
    Rectangle snookerCard = { 580, 260, 320, 280 };
    bool hoverSnooker = CheckCollisionPointRec(mouse, snookerCard);
    
    // Pool Card drawing
    Rectangle pCardDraw = poolCard;
    if (hoverPool) {
        pCardDraw.x -= 4;
        pCardDraw.y -= 4;
        pCardDraw.width += 8;
        pCardDraw.height += 8;
    }
    DrawRectangleRounded(pCardDraw, 0.06f, 8, hoverPool ? Color{ 16, 28, 48, 240 } : Color{ 12, 18, 30, 220 });
    Color poolBorderColor = hoverPool ? Color{ 40, 140, 235, 255 } : Color{ 24, 60, 100, 255 };
    DrawRectangleRoundedLines(pCardDraw, 0.06f, 8, poolBorderColor);
    
    // Pool Logo Icon
    Vector2 poolCenter = { pCardDraw.x + pCardDraw.width * 0.5f, pCardDraw.y + 75.0f };
    DrawCircleSector(poolCenter, 36.0f, 0, 360, 32, Color{ 30, 70, 130, 255 });
    DrawCircleSector(poolCenter, 32.0f, 0, 360, 32, Color{ 15, 15, 15, 255 });
    DrawCircleSector(poolCenter, 14.0f, 0, 360, 32, WHITE);
    DrawTextEx(fontToUse, "8", Vector2{ poolCenter.x - 5, poolCenter.y - 10 }, 18, 0, Color{ 15, 15, 15, 255 });
    
    float cardTitleSize = 22.0f;
    Vector2 poolTitleDim = MeasureTextEx(fontToUse, "8-BALL POOL", cardTitleSize, spacing);
    DrawTextEx(fontToUse, "8-BALL POOL", Vector2{ pCardDraw.x + (pCardDraw.width - poolTitleDim.x) * 0.5f, pCardDraw.y + 130.0f }, cardTitleSize, spacing, Color{ 230, 240, 255, 255 });
    
    const char* poolDesc = "Play standard 15-ball billiards. Master your angles, pocket all solids or stripes, and sink the black 8-ball to claim victory.";
    DrawTextWrapped(fontToUse, poolDesc, Rectangle{ pCardDraw.x + 20, pCardDraw.y + 165, pCardDraw.width - 40, 100 }, 13.0f, spacing, Color{ 150, 175, 205, 255 });
    
    // Snooker Card drawing
    Rectangle sCardDraw = snookerCard;
    if (hoverSnooker) {
        sCardDraw.x -= 4;
        sCardDraw.y -= 4;
        sCardDraw.width += 8;
        sCardDraw.height += 8;
    }
    DrawRectangleRounded(sCardDraw, 0.06f, 8, hoverSnooker ? Color{ 14, 38, 28, 240 } : Color{ 10, 24, 18, 220 });
    Color snookerBorderColor = hoverSnooker ? Color{ 45, 195, 120, 255 } : Color{ 22, 85, 52, 255 };
    DrawRectangleRoundedLines(sCardDraw, 0.06f, 8, snookerBorderColor);
    
    // Snooker Logo Icon
    Vector2 snCenter1 = { sCardDraw.x + sCardDraw.width * 0.5f - 12.0f, sCardDraw.y + 70.0f };
    Vector2 snCenter2 = { sCardDraw.x + sCardDraw.width * 0.5f + 12.0f, sCardDraw.y + 70.0f };
    Vector2 snCenter3 = { sCardDraw.x + sCardDraw.width * 0.5f, sCardDraw.y + 88.0f };
    DrawCircleSector(snCenter1, 14.0f, 0, 360, 32, Color{ 210, 35, 40, 255 });
    DrawCircleSector(snCenter2, 14.0f, 0, 360, 32, Color{ 235, 195, 30, 255 });
    DrawCircleSector(snCenter3, 14.0f, 0, 360, 32, Color{ 15, 15, 15, 255 });
    
    Vector2 snookerTitleDim = MeasureTextEx(fontToUse, "SNOOKER MODE", cardTitleSize, spacing);
    DrawTextEx(fontToUse, "SNOOKER MODE", Vector2{ sCardDraw.x + (sCardDraw.width - snookerTitleDim.x) * 0.5f, sCardDraw.y + 130.0f }, cardTitleSize, spacing, Color{ 230, 240, 255, 255 });
    
    const char* snookerDesc = "Play official 22-ball Snooker rules. Alternate pocketing red and high-value colored balls to score points and build massive streaks.";
    DrawTextWrapped(fontToUse, snookerDesc, Rectangle{ sCardDraw.x + 20, sCardDraw.y + 165, sCardDraw.width - 40, 100 }, 13.0f, spacing, Color{ 150, 175, 205, 255 });
    
    // Footer
    const char* footerText = "F5: Toggle Fullscreen  |  Mouse: Aim / Adjust Power  |  Left-Click: Shoot";
    Vector2 footDim = MeasureTextEx(fontToUse, footerText, 13.0f, spacing);
    DrawTextEx(fontToUse, footerText, Vector2{ 540.0f - footDim.x * 0.5f, 600.0f }, 13.0f, spacing, Color{ 100, 125, 155, 255 });
}

void Game::DrawGameEndScreen() const {
    DrawGameplay();
    
    DrawRectangle(0, 0, 1080, 720, Color{ 8, 14, 22, 225 });
    
    Rectangle panel = { 290, 120, 500, 450 };
    DrawRectangleRounded(panel, 0.05f, 8, Color{ 14, 22, 34, 250 });
    Color panelBorder = isVictory ? Color{ 46, 204, 113, 255 } : Color{ 231, 76, 60, 255 };
    DrawRectangleRoundedLines(panel, 0.05f, 8, panelBorder);
    
    Font fontToUse = (mainFont.texture.id == 0) ? GetFontDefault() : mainFont;
    float spacing = (mainFont.texture.id == 0) ? 2.0f : 1.0f;
    
    const char* headerText = isVictory ? "VICTORY" : "GAME OVER";
    Color headerColor = isVictory ? Color{ 46, 204, 113, 255 } : Color{ 231, 76, 60, 255 };
    float headerSize = 44.0f;
    Vector2 headDim = MeasureTextEx(fontToUse, headerText, headerSize, spacing * 2.0f);
    DrawTextEx(fontToUse, headerText, Vector2{ 540.0f - headDim.x * 0.5f, 150.0f }, headerSize, spacing * 2.0f, headerColor);
    
    float msgSize = 15.0f;
    Vector2 msgDim = MeasureTextEx(fontToUse, gameOverMessage, msgSize, spacing);
    DrawTextEx(fontToUse, gameOverMessage, Vector2{ 540.0f - msgDim.x * 0.5f, 210.0f }, msgSize, spacing, Color{ 170, 195, 225, 255 });
    
    DrawLine(panel.x + 30, 240, panel.x + panel.width - 30, 240, Color{ 36, 60, 96, 255 });
    
    int labelX = panel.x + 50;
    int valueX = panel.x + panel.width - 170;
    
    // Stat 1: Mode
    const char* modeVal = (mode == MODE_SNOOKER) ? "Official Snooker" : ((mode == MODE_8BALL) ? "8-Ball Pool" : "Sandbox");
    DrawTextEx(fontToUse, "Game Mode:", Vector2{ (float)labelX, 260.0f }, 15.0f, spacing, Color{ 120, 145, 175, 255 });
    DrawTextEx(fontToUse, modeVal, Vector2{ (float)valueX, 260.0f }, 15.0f, spacing, Color{ 230, 240, 255, 255 });
    
    // Stat 2: Total Shots
    char shotsVal[16];
    snprintf(shotsVal, sizeof(shotsVal), "%d", shots);
    DrawTextEx(fontToUse, "Total Shots:", Vector2{ (float)labelX, 295.0f }, 15.0f, spacing, Color{ 120, 145, 175, 255 });
    DrawTextEx(fontToUse, shotsVal, Vector2{ (float)valueX, 295.0f }, 15.0f, spacing, Color{ 230, 240, 255, 255 });
    
    // Stat 3: Fouls
    char foulsVal[16];
    snprintf(foulsVal, sizeof(foulsVal), "%d", fouls);
    DrawTextEx(fontToUse, "Fouls Committed:", Vector2{ (float)labelX, 330.0f }, 15.0f, spacing, Color{ 120, 145, 175, 255 });
    DrawTextEx(fontToUse, foulsVal, Vector2{ (float)valueX, 330.0f }, 15.0f, spacing, (fouls > 0) ? Color{ 230, 100, 100, 255 } : Color{ 230, 240, 255, 255 });
    
    if (mode == MODE_SNOOKER) {
        // Stat 4: Final Score
        char scoreVal[16];
        snprintf(scoreVal, sizeof(scoreVal), "%d", score);
        DrawTextEx(fontToUse, "Final Score:", Vector2{ (float)labelX, 365.0f }, 15.0f, spacing, Color{ 120, 145, 175, 255 });
        DrawTextEx(fontToUse, scoreVal, Vector2{ (float)valueX, 365.0f }, 15.0f, spacing, Color{ 110, 210, 130, 255 });
        
        // Stat 5: Best Streak
        char streakVal[16];
        snprintf(streakVal, sizeof(streakVal), "x%d", comboStreak);
        DrawTextEx(fontToUse, "Combo Streak:", Vector2{ (float)labelX, 400.0f }, 15.0f, spacing, Color{ 120, 145, 175, 255 });
        DrawTextEx(fontToUse, streakVal, Vector2{ (float)valueX, 400.0f }, 15.0f, spacing, Color{ 235, 195, 30, 255 });
    } else {
        // Stat 4: Sunk Balls
        char sunkVal[16];
        snprintf(sunkVal, sizeof(sunkVal), "%d / 15", pocketedCount);
        DrawTextEx(fontToUse, "Balls Pocketed:", Vector2{ (float)labelX, 365.0f }, 15.0f, spacing, Color{ 120, 145, 175, 255 });
        DrawTextEx(fontToUse, sunkVal, Vector2{ (float)valueX, 365.0f }, 15.0f, spacing, Color{ 110, 210, 130, 255 });
    }
    
    DrawLine(panel.x + 30, 430, panel.x + panel.width - 30, 430, Color{ 36, 60, 96, 255 });
    
    // Action Buttons
    Vector2 mouse = GetScaledMousePosition(false);
    Rectangle playAgainBtn = { 360, 450, 160, 45 };
    Rectangle mainMenuBtn = { 560, 450, 160, 45 };
    
    bool hoverAgain = CheckCollisionPointRec(mouse, playAgainBtn);
    bool hoverMenu = CheckCollisionPointRec(mouse, mainMenuBtn);
    
    // Draw Play Again
    DrawRectangleRounded(playAgainBtn, 0.22f, 4, hoverAgain ? Color{ 46, 204, 113, 200 } : Color{ 30, 70, 130, 255 });
    DrawRectangleRoundedLines(playAgainBtn, 0.22f, 4, hoverAgain ? Color{ 46, 204, 113, 255 } : Color{ 48, 80, 128, 255 });
    Vector2 playTextDim = MeasureTextEx(fontToUse, "PLAY AGAIN", 13.0f, spacing);
    DrawTextEx(fontToUse, "PLAY AGAIN", Vector2{ playAgainBtn.x + (playAgainBtn.width - playTextDim.x) * 0.5f, playAgainBtn.y + (playAgainBtn.height - playTextDim.y) * 0.5f }, 13.0f, spacing, WHITE);
    
    // Draw Main Menu
    DrawRectangleRounded(mainMenuBtn, 0.22f, 4, hoverMenu ? Color{ 36, 60, 96, 255 } : Color{ 22, 36, 56, 255 });
    DrawRectangleRoundedLines(mainMenuBtn, 0.22f, 4, Color{ 48, 80, 128, 255 });
    Vector2 menuTextDim = MeasureTextEx(fontToUse, "MAIN MENU", 13.0f, spacing);
    DrawTextEx(fontToUse, "MAIN MENU", Vector2{ mainMenuBtn.x + (mainMenuBtn.width - menuTextDim.x) * 0.5f, mainMenuBtn.y + (mainMenuBtn.height - menuTextDim.y) * 0.5f }, 13.0f, spacing, Color{ 210, 230, 255, 255 });
}

void Game::Draw() const {
    if (state == STATE_MAIN_MENU) {
        DrawMainMenu();
    } else if (state == STATE_GAME_END) {
        DrawGameEndScreen();
    } else {
        DrawGameplay();
    }
}

Vector2 Game::GetSnookerSpot(int ballNumber) const {
    float centerY = table.top + table.height * 0.5f;
    float baulkX = table.left + table.width * 0.206f;
    float D_radius = table.width * (11.5f / 140.5f);
    float pinkX = table.left + table.width * 0.75f;
    float blackX = table.right - table.width * (12.75f / 140.5f);
    
    switch (ballNumber) {
        case 17: return Vector2{ baulkX, centerY + D_radius }; // Yellow
        case 18: return Vector2{ baulkX, centerY - D_radius }; // Green
        case 19: return Vector2{ baulkX, centerY };           // Brown
        case 20: return Vector2{ table.left + table.width * 0.50f, centerY }; // Blue
        case 21: return Vector2{ pinkX, centerY };            // Pink
        case 22: return Vector2{ blackX, centerY };           // Black
        case 0:  return Vector2{ table.left + table.width * 0.16f, centerY + 20.0f }; // Cue Ball (default)
        default: return Vector2{ baulkX, centerY };
    }
}

void Game::SpotSnookerBall(Ball& b) {
    Vector2 spot = GetSnookerSpot(b.number);
    bool occupied = true;
    float shift = 0.0f;
    
    int fallbackSpots[] = { 22, 21, 20, 19, 18, 17 };
    
    // 1. Try home spot
    bool homeFree = true;
    for (const auto& other : balls) {
        if (&other != &b && !other.isPocketed && Vector2Distance(spot, other.position) < b.radius * 1.95f) {
            homeFree = false;
            break;
        }
    }
    
    if (homeFree) {
        b.Reset(spot);
        return;
    }
    
    // 2. Try other spots in descending order of color value
    for (int spotNum : fallbackSpots) {
        if (spotNum == b.number) continue;
        Vector2 altSpot = GetSnookerSpot(spotNum);
        bool altFree = true;
        for (const auto& other : balls) {
            if (&other != &b && !other.isPocketed && Vector2Distance(altSpot, other.position) < b.radius * 1.95f) {
                altFree = false;
                break;
            }
        }
        if (altFree) {
            b.Reset(altSpot);
            return;
        }
    }
    
    // 3. Shifting horizontally along centerline if all spots are occupied
    while (occupied) {
        Vector2 candidate = spot;
        candidate.x += shift;
        
        bool overlap = false;
        if (candidate.x < table.left + b.radius || candidate.x > table.right - b.radius) {
            overlap = true; 
        } else {
            for (const auto& other : balls) {
                if (&other != &b && !other.isPocketed && Vector2Distance(candidate, other.position) < b.radius * 1.95f) {
                    overlap = true;
                    break;
                }
            }
        }
        
        if (!overlap) {
            spot = candidate;
            occupied = false;
        } else {
            // Alternating shift: +2*radius, -2*radius, +4*radius, -4*radius...
            if (shift >= 0.0f) {
                shift = -(shift + b.radius * 2.05f);
            } else {
                shift = -shift;
            }
        }
    }
    
    b.Reset(spot);
}
