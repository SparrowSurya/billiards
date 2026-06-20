# Championship Billiards 2D

A premium, high-fidelity single-player Billiards simulation built in C++ using the Raylib graphics framework. The game features realistic multi-iterative 2D physics, slingshot point-drag aiming mechanics, programmatic sound synthesis (no external assets required), and a sleek modern HUD.

---

## 1. Prerequisites & Setup

The project relies on CMake for build configuration and links against the local Raylib submodule inside `external/raylib`.

### Dependencies (Linux)
Ensure you have standard C++ development tools and graphics library headers installed. On Debian/Ubuntu systems:
```bash
sudo apt update
sudo apt install build-essential cmake libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev glslang-tools
```

---

## 2. How to Build & Run

A convenience `Makefile` is provided in the project root to wrap CMake commands.

### Build and Run (Quickstart)
To automatically configure, build, and run the game, simply execute:
```bash
make run
```

### Alternative Commands
*   **Compile only**: `make build`
*   **Clean build directory**: `make clean`
*   **Rebuild from scratch**: `make rebuild`
*   **Release build compilation**: `make release`

---

## 3. How to Play & Controls

The game operates using an intuitive **Slingshot Point-Drag System**:

1.  **Aiming & Charging**:
    *   Click and hold the **Left Mouse Button (LMB)** anywhere on the screen (when the balls are completely stationary).
    *   **Drag the mouse** away from the cue ball to charge power.
    *   The cue stick will appear behind the cue ball, aligned in the opposite (hit) direction.
    *   A dotted guideline will extend from the cue ball, projecting the collision path, target ball separation angle, and ghost ball placement.
2.  **Firing**:
    *   Release the **LMB** to take the shot.
    *   The power of the shot is determined by the drag distance (represented by the pull distance of the stick and the bottom-left **POWER** indicator).
3.  **Cancelling a Shot**:
    *   If you change your mind, drag the mouse back close to the click origin (under an 8px drag threshold) and release **LMB** to cancel the shot safely.
4.  **Foul Placement (Ball-in-Hand)**:
    *   When you commit a foul, the cue ball goes "in hand".
    *   Move your mouse cursor over the table felt to slide the cue ball.
    *   If the ball turns **Red**, it is overlapping an active object ball and cannot be placed.
    *   If the ball is **White/Transparent**, click the **LMB** to place it and resume play.

---

## 4. Game Modes & Rules

You can toggle between two modes using the top-right header HUD:

### A. Solo 8-Ball Challenge (Standard Rules)
*   **Objective**: Pocket all 15 object balls (solids and stripes) and pocket the **8-Ball last**.
*   **Defeat Conditions**:
    *   Sinking the 8-Ball early (while other object balls are still active on the table) results in immediate defeat.
    *   Sinking the 8-Ball on the final shot, but scratching the cue ball also results in defeat.
*   **Foul Conditions** (turns cue ball into placement state):
    *   **Scratch**: Pocketing the cue ball.
    *   **Hit Nothing**: The cue ball fails to make contact with any object ball during a shot.
*   **Stats Tracked**: Total Shots Taken, Fouls Committed, and balls Sunk.

### B. Free Practice Sandbox
*   A relaxed sandbox mode with no foul penalties or game-over conditions.
*   If you pocket the cue ball or 8-ball, they instantly respawn back onto the table.
*   Perfect for practicing banks, rebounds, combos, and cue control.

---

## 5. Technical Highlights

*   **Iterative Physics Sub-stepping**: Runs 12 physics sub-steps per frame, with **4 nested constraint resolution iterations** per step. This distributes break impact forces snugly through the rack, preventing overlaps and producing stable breaks.
*   **Raycasted Path Predictions**: Performs ray-sphere intersecting mathematics to trace aiming lines, render a ghost ball outline, and draw the exact 90-degree separation vectors of target/cue exit paths.
*   **Zero-Asset Audio Synthesis**: Generates sound waves dynamically in memory using PCM wave-shaping mathematical formulas (sine-waves with rapid exponential decay) to synthesize clacks, thuds, and pocket sinks on the fly.
*   **Premium Visuals**: Styled with a Slate Indigo velvet felt, Mahogany rails, silver sight diamonds, glossy speculative ball highlights, and soft radial drop shadows under balls.
