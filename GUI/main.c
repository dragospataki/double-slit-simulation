#include "raylib.h"
#include "raymath.h"
#include "../Services/simulation.h"
#include <stdlib.h>
#include <time.h>
#include <math.h>

// Convert simulation wavelength (0.15..0.90) -> visible light RGB (380nm violet to 700nm red)
static Color WavelengthToSpectrumColor(double wl, unsigned char alpha) {
    double t = (wl - 0.15) / (0.90 - 0.15);
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;

    // 380nm (violet) -> 470nm (blue-cyan) -> 530nm (green) -> 590nm (yellow-orange) -> 700nm (deep red)
    double r = 0.0, g = 0.0, b = 0.0;
    if (t < 0.20) {
        double u = t / 0.20;
        r = 0.55 * (1.0 - u);
        g = 0.15 * u;
        b = 1.0;
    } else if (t < 0.42) {
        double u = (t - 0.20) / 0.22;
        r = 0.0;
        g = 0.15 + 0.85 * u;
        b = 1.0;
    } else if (t < 0.62) {
        double u = (t - 0.42) / 0.20;
        r = 0.0;
        g = 1.0;
        b = 1.0 - u;
    } else if (t < 0.82) {
        double u = (t - 0.62) / 0.20;
        r = u;
        g = 1.0;
        b = 0.0;
    } else {
        double u = (t - 0.82) / 0.18;
        r = 1.0;
        g = 1.0 - 0.90 * u;
        b = 0.0;
    }

    return (Color){ (unsigned char)(r * 255), (unsigned char)(g * 255), (unsigned char)(b * 255), alpha };
}

static bool DrawLabSlider(Rectangle bounds, const char *label, double *value, double min_val, double max_val, const char *fmt, Color accent) {
    bool changed = false;
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, bounds);

    if (hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        double t = (mouse.x - bounds.x) / bounds.width;
        if (t < 0.0) t = 0.0;
        if (t > 1.0) t = 1.0;
        double new_val = min_val + t * (max_val - min_val);
        if (new_val != *value) {
            *value = new_val;
            changed = true;
        }
    }

    float pct = (float)((*value - min_val) / (max_val - min_val));
    if (pct < 0.0f) pct = 0.0f;
    if (pct > 1.0f) pct = 1.0f;

    DrawText(label, (int)bounds.x, (int)bounds.y - 19, 15, LIGHTGRAY);
    const char *val_txt = TextFormat(fmt, *value);
    int txt_w = MeasureText(val_txt, 15);
    DrawText(val_txt, (int)(bounds.x + bounds.width - txt_w), (int)bounds.y - 19, 15, accent);

    DrawRectangleRounded(bounds, 0.5f, 8, (Color){ 35, 42, 58, 255 });
    Rectangle fill = { bounds.x, bounds.y, bounds.width * pct, bounds.height };
    DrawRectangleRounded(fill, 0.5f, 8, accent);

    float knob_x = bounds.x + bounds.width * pct;
    float knob_y = bounds.y + bounds.height * 0.5f;
    DrawCircle((int)knob_x, (int)knob_y, hovered ? 7.5f : 6.0f, RAYWHITE);

    return changed;
}

static bool DrawLabButton(Rectangle bounds, const char *text, Color base_col, Color active_col, bool is_active) {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, bounds);
    Color col = is_active ? active_col : base_col;
    if (hovered) {
        col.r = (unsigned char)(col.r + (255 - col.r) * 0.18f);
        col.g = (unsigned char)(col.g + (255 - col.g) * 0.18f);
        col.b = (unsigned char)(col.b + (255 - col.b) * 0.18f);
    }

    DrawRectangleRounded(bounds, 0.25f, 8, col);
    DrawRectangleRoundedLinesEx(bounds, 0.25f, 8, 1.5f, (Color){ 255, 255, 255, 60 });

    int txt_w = MeasureText(text, 15);
    DrawText(text, (int)(bounds.x + (bounds.width - txt_w) * 0.5f), (int)(bounds.y + (bounds.height - 15) * 0.5f), 15, RAYWHITE);

    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

int main(void) {
    srand((unsigned int)time(NULL));

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(1440, 900, "Quantum Double-Slit Simulation");
    SetTargetFPS(60);

    SimulationState sim;
    sim_init(&sim);

    Camera3D camera = { 0 };
    camera.position = (Vector3){ 10.5f, 8.0f, -1.0f };
    camera.target   = (Vector3){  0.0f, 0.8f, -0.5f };
    camera.up       = (Vector3){  0.0f, 1.0f,  0.0f };
    camera.fovy     = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    double spawn_rate_d = 5.0;
    double screen_dist  = sim.config.screen_z - sim.config.barrier_z;
    bool show_histogram = true;

    while (!WindowShouldClose()) {
        Rectangle panel = { 18, 18, 326, 575 };
        bool mouse_over_ui = CheckCollisionPointRec(GetMousePosition(), panel);

        if (!mouse_over_ui && IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
            UpdateCamera(&camera, CAMERA_FREE);
        } else {
            float speed = 9.0f * GetFrameTime();
            Vector3 forward = Vector3Normalize(Vector3Subtract(camera.target, camera.position));
            Vector3 right   = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
            Vector3 move    = { 0 };

            if (IsKeyDown(KEY_W)) move = Vector3Add(move, Vector3Scale(forward, speed));
            if (IsKeyDown(KEY_S)) move = Vector3Subtract(move, Vector3Scale(forward, speed));
            if (IsKeyDown(KEY_D)) move = Vector3Add(move, Vector3Scale(right, speed));
            if (IsKeyDown(KEY_A)) move = Vector3Subtract(move, Vector3Scale(right, speed));
            if (IsKeyDown(KEY_E)) move.y += speed;
            if (IsKeyDown(KEY_Q)) move.y -= speed;

            camera.position = Vector3Add(camera.position, move);
            camera.target   = Vector3Add(camera.target, move);
        }

        bool params_changed = false;

        if (IsKeyPressed(KEY_M)) {
            sim.config.wave_mode = !sim.config.wave_mode;
            sim_clear_hits(&sim);
        }
        if (IsKeyPressed(KEY_O)) {
            sim.config.observer_on = !sim.config.observer_on;
            if (!sim.config.observer_on) sim.config.quantum_eraser = false;
            params_changed = true;
        }
        if (IsKeyPressed(KEY_R)) {
            if (sim.config.observer_on) {
                sim.config.quantum_eraser = !sim.config.quantum_eraser;
                params_changed = true;
            }
        }
        if (IsKeyPressed(KEY_H)) {
            show_histogram = !show_histogram;
        }
        if (IsKeyPressed(KEY_C)) {
            sim_clear_hits(&sim);
        }

        sim_update(&sim, GetFrameTime(), (int)spawn_rate_d);

        // Live spectrum colors driven directly by current wavelength
        Color spec_col  = WavelengthToSpectrumColor(sim.config.wavelength, 255);
        Color spec_ray  = WavelengthToSpectrumColor(sim.config.wavelength, 130);
        Color spec_slit = WavelengthToSpectrumColor(sim.config.wavelength, 150);
        Color spec_hit  = WavelengthToSpectrumColor(sim.config.wavelength, 95);

        // Compute dynamic peak intensity so the curve & screen bands always scale cleanly inside the screen
        double max_intensity = 0.01;
        for (int i = 0; i < SCREEN_SAMPLES_X; i++) {
            if (sim.intensity[i] > max_intensity) max_intensity = sim.intensity[i];
        }

        BeginDrawing();
            ClearBackground((Color){ 16, 19, 28, 255 });

            BeginMode3D(camera);
                DrawGrid(20, 1.0f);

                float src_z    = (float)sim.config.source_z;
                float bz       = (float)sim.config.barrier_z;
                float sz       = (float)sim.config.screen_z;
                float half_sep = (float)(sim.config.slit_separation * 0.5);
                float slit_w   = (float)sim.config.slit_width;
                float slit_h   = (float)sim.config.slit_height;

                // 1. SPECTRUM-COLORED LIGHT SOURCE BEHIND THE WALL
                DrawCube((Vector3){ 0.0f, 1.0f, src_z - 0.5f }, 1.2f, 1.2f, 1.0f, (Color){ 70, 78, 95, 255 });
                DrawCylinderEx((Vector3){ 0.0f, 1.0f, src_z - 0.1f }, (Vector3){ 0.0f, 1.0f, src_z + 0.35f },
                               0.42f, 0.42f, 20, LIGHTGRAY);
                DrawSphere((Vector3){ 0.0f, 1.0f, src_z + 0.35f }, 0.32f, spec_col);

                Vector3 emitter_tip = (Vector3){ 0.0f, 1.0f, src_z + 0.35f };
                
                for (int r = -3; r <= 3; r++) {
                    float ray_y = 1.15f + r * (slit_h * 0.14f);
                    DrawLine3D(emitter_tip, (Vector3){ -half_sep, ray_y, bz }, spec_ray);
                    DrawLine3D(emitter_tip, (Vector3){  half_sep, ray_y, bz }, spec_ray);
                }

                // 2. DOUBLE-SLIT BARRIER WALL
                float wall_total = 8.4f;
                float side_w = (wall_total * 0.5f) - half_sep - (slit_w * 0.5f);
                float center_w = (half_sep * 2.0f) - slit_w;

                if (side_w > 0.05f) {
                    float side_x = half_sep + (slit_w * 0.5f) + (side_w * 0.5f);
                    DrawCube((Vector3){ -side_x, 1.15f, bz }, side_w, 2.3f, 0.18f, (Color){ 90, 98, 118, 235 });
                    DrawCube((Vector3){  side_x, 1.15f, bz }, side_w, 2.3f, 0.18f, (Color){ 90, 98, 118, 235 });
                }
                if (center_w > 0.05f) {
                    DrawCube((Vector3){ 0.0f, 1.15f, bz }, center_w, 2.3f, 0.18f, (Color){ 90, 98, 118, 235 });
                }

                // Glowing slit apertures matching current wavelength
                DrawCube((Vector3){ -half_sep, 1.15f, bz }, slit_w, slit_h, 0.10f, spec_slit);
                DrawCube((Vector3){  half_sep, 1.15f, bz }, slit_w, slit_h, 0.10f, spec_slit);

                // Observer detectors & Quantum Eraser polarizer plate
                if (sim.config.observer_on) {
                    DrawSphere((Vector3){ -half_sep, 2.45f, bz }, 0.18f, RED);
                    DrawSphere((Vector3){  half_sep, 2.45f, bz }, 0.18f, RED);

                    if (sim.config.quantum_eraser) {
                        DrawCube((Vector3){ 0.0f, 1.15f, bz + 0.65f }, 4.6f, 2.1f, 0.04f, (Color){ 180, 90, 255, 70 });
                    }
                }

                // 3. DETECTOR SCREEN BACKING
                DrawCube((Vector3){ 0.0f, 1.15f, sz + 0.08f }, (float)sim.config.screen_width + 0.4f, 2.3f, 0.1f, (Color){ 26, 30, 42, 255 });

                // 4A. WAVE MODE (Fine 160x160 wave cells colored by wavelength)
                if (sim.config.wave_mode) {
                    double half_w = sim.config.screen_width * 0.5;
                    double dx = sim.config.screen_width / (WAVE_GRID_X - 1);
                    double dz = (sim.config.screen_z - sim.config.source_z) / (WAVE_GRID_Z - 1);

                    for (int iz = 0; iz < WAVE_GRID_Z; iz++) {
                        float z = (float)(sim.config.source_z + iz * dz);
                        for (int ix = 0; ix < WAVE_GRID_X; ix++) {
                            float x = (float)(-half_w + ix * dx);
                            float amp = (float)sim.wave_field[iz][ix];

                            float y = 0.50f + amp * 0.36f;
                            float b = (amp + 1.0f) * 0.5f;
                            if (b < 0.0f) b = 0.0f;
                            if (b > 1.0f) b = 1.0f;

                            float glow = b * b;
                            Color wave_col = (Color){
                                (unsigned char)(12 + spec_col.r * b + (255 - spec_col.r) * glow * 0.35f),
                                (unsigned char)(14 + spec_col.g * b + (255 - spec_col.g) * glow * 0.35f),
                                (unsigned char)(22 + spec_col.b * b + (255 - spec_col.b) * glow * 0.35f),
                                245
                            };
                            DrawCube((Vector3){ x, y, z }, (float)dx * 0.92f, 0.045f, (float)dz * 0.92f, wave_col);
                        }
                    }

                    // 2D interference & diffraction pattern on the detector screen
                    double half_h = sim.config.screen_height * 0.5;
                    double s_dx = sim.config.screen_width  / (SCREEN_SAMPLES_X - 1);
                    double s_dy = sim.config.screen_height / (SCREEN_SAMPLES_Y - 1);

                    for (int iy = 0; iy < SCREEN_SAMPLES_Y; iy += 2) {
                        float y = (float)(1.15 - half_h + iy * s_dy);
                        for (int ix = 0; ix < SCREEN_SAMPLES_X; ix += 2) {
                            float x = (float)(-half_w + ix * s_dx);
                            float norm = (float)(sim.intensity_2d[iy][ix] / max_intensity);
                            if (norm > 1.0f) norm = 1.0f;

                            Color fringe_col = (Color){
                                (unsigned char)(15 + spec_col.r * norm),
                                (unsigned char)(18 + spec_col.g * norm),
                                (unsigned char)(26 + spec_col.b * norm),
                                255
                            };
                            DrawCube((Vector3){ x, y, sz - 0.02f }, (float)s_dx * 2.05f, (float)s_dy * 2.05f, 0.04f, fringe_col);
                        }
                    }
                }
                // 4B. PARTICLE MODE (Photons, hits & live experimental histogram)
                else {
                    for (int i = 0; i < sim.hit_count; i++) {
                        DrawCube((Vector3){ (float)sim.hits[i].x, (float)sim.hits[i].y, (float)sim.hits[i].z },
                                 0.032f, 0.032f, 0.02f, spec_hit);
                    }

                    for (int i = 0; i < MAX_PARTICLES; i++) {
                        if (sim.particles[i].active) {
                            DrawSphere((Vector3){ (float)sim.particles[i].pos.x, (float)sim.particles[i].pos.y, (float)sim.particles[i].pos.z },
                                       0.0020f, spec_col);
                        }
                    }

                    // Live Experimental Histogram Overlay
                    if (show_histogram && sim.hit_count > 0) {
                        const int NUM_BINS = 80;
                        int bins[80] = { 0 };
                        int max_bin = 1;
                        double half_w = sim.config.screen_width * 0.5;

                        for (int i = 0; i < sim.hit_count; i++) {
                            double norm_x = (sim.hits[i].x + half_w) / sim.config.screen_width;
                            int b = (int)(norm_x * NUM_BINS);
                            if (b < 0) b = 0;
                            if (b >= NUM_BINS) b = NUM_BINS - 1;
                            bins[b]++;
                            if (bins[b] > max_bin) max_bin = bins[b];
                        }

                        float bin_w = (float)(sim.config.screen_width / NUM_BINS);
                        Color hist_col = WavelengthToSpectrumColor(sim.config.wavelength, 110);

                        for (int b = 0; b < NUM_BINS; b++) {
                            if (bins[b] == 0) continue;
                            float h = ((float)bins[b] / (float)max_bin) * 2.05f;
                            float bx = (float)(-half_w + (b + 0.5f) * bin_w);
                            DrawCube((Vector3){ bx, 0.08f + h * 0.5f, sz - 0.045f },
                                     bin_w * 0.88f, h, 0.02f, hist_col);
                        }
                    }
                }

                // Smooth centerline theoretical intensity curve |psi|^2 (colored to match wavelength!)
                double half_w = sim.config.screen_width * 0.5;
                for (int i = 0; i < SCREEN_SAMPLES_X - 1; i++) {
                    float x0 = (float)(-half_w + (sim.config.screen_width * i) / (SCREEN_SAMPLES_X - 1));
                    float x1 = (float)(-half_w + (sim.config.screen_width * (i + 1)) / (SCREEN_SAMPLES_X - 1));
                    float y0 = (float)(sim.intensity[i] / max_intensity) * 2.05f + 0.08f;
                    float y1 = (float)(sim.intensity[i + 1] / max_intensity) * 2.05f + 0.08f;
                    DrawLine3D((Vector3){ x0, y0, sz - 0.06f }, (Vector3){ x1, y1, sz - 0.06f }, spec_col);
                }
            EndMode3D();

            // --- QUANTUM LAB CONTROL PANEL ---
            DrawRectangleRounded(panel, 0.04f, 10, (Color){ 20, 25, 36, 225 });
            DrawRectangleRoundedLinesEx(panel, 0.04f, 10, 1.5f, (Color){ 70, 90, 120, 180 });

            DrawText("QUANTUM LAB CONTROLS", 34, 30, 19, RAYWHITE);
            DrawLine(34, 56, 328, 56, (Color){ 60, 75, 100, 180 });

            if (DrawLabButton((Rectangle){ 34, 68, 140, 32 },
                              sim.config.wave_mode ? "MODE: WAVE" : "MODE: PARTICLE",
                              (Color){ 160, 120, 20, 255 }, (Color){ 0, 140, 200, 255 }, sim.config.wave_mode)) {
                sim.config.wave_mode = !sim.config.wave_mode;
                sim_clear_hits(&sim);
            }

            if (DrawLabButton((Rectangle){ 186, 68, 140, 32 },
                              sim.config.observer_on ? "OBSERVER: ON" : "OBSERVER: OFF",
                              (Color){ 35, 135, 75, 255 }, (Color){ 195, 45, 55, 255 }, sim.config.observer_on)) {
                sim.config.observer_on = !sim.config.observer_on;
                if (!sim.config.observer_on) sim.config.quantum_eraser = false;
                params_changed = true;
            }

            if (DrawLabButton((Rectangle){ 34, 108, 292, 32 },
                              sim.config.quantum_eraser ? "QUANTUM ERASER [R]: ACTIVE (Restored!)" : "QUANTUM ERASER [R]: OFF",
                              (Color){ 45, 50, 68, 255 }, (Color){ 140, 65, 210, 255 }, sim.config.quantum_eraser)) {
                if (sim.config.observer_on) {
                    sim.config.quantum_eraser = !sim.config.quantum_eraser;
                    params_changed = true;
                }
            }

            if (DrawLabButton((Rectangle){ 34, 148, 292, 30 },
                              show_histogram ? "LIVE HISTOGRAM [H]: ON" : "LIVE HISTOGRAM [H]: OFF",
                              (Color){ 45, 50, 68, 255 }, (Color){ 30, 135, 155, 255 }, show_histogram)) {
                show_histogram = !show_histogram;
            }

            double nm = 380.0 + ((sim.config.wavelength - 0.15) / (0.90 - 0.15)) * (700.0 - 380.0);
            if (DrawLabSlider((Rectangle){ 34, 212, 292, 10 }, TextFormat("Wavelength (%.0f nm)", nm),
                              &sim.config.wavelength, 0.15, 0.90, "%.2f", spec_col)) {
                params_changed = true;
            }
            if (DrawLabSlider((Rectangle){ 34, 264, 292, 10 }, "Slit Separation (d)",
                              &sim.config.slit_separation, 0.50, 3.60, "%.2f", SKYBLUE)) {
                params_changed = true;
            }

            double max_slit_w = sim.config.slit_separation * 0.75;
            if (max_slit_w > 1.40) max_slit_w = 1.40;
            if (sim.config.slit_width > max_slit_w) {
                sim.config.slit_width = max_slit_w;
                params_changed = true;
            }
            if (DrawLabSlider((Rectangle){ 34, 316, 292, 10 }, "Slit Width (a - X Diffraction)",
                              &sim.config.slit_width, 0.10, max_slit_w, "%.2f", SKYBLUE)) {
                params_changed = true;
            }

            if (DrawLabSlider((Rectangle){ 34, 368, 292, 10 }, "Slit Height (b - Y Diffraction)",
                              &sim.config.slit_height, 0.25, 1.90, "%.2f", SKYBLUE)) {
                params_changed = true;
            }

            if (DrawLabSlider((Rectangle){ 34, 420, 292, 10 }, "Screen Distance (L)",
                              &screen_dist, 2.50, 7.00, "%.2f", SKYBLUE)) {
                sim.config.screen_z = sim.config.barrier_z + screen_dist;
                params_changed = true;
            }

            DrawLabSlider((Rectangle){ 34, 472, 292, 10 }, "Emission Rate", &spawn_rate_d, 1.0, 20.0, "%.0f / frame", SKYBLUE);

            if (DrawLabButton((Rectangle){ 34, 512, 145, 32 }, "CLEAR SCREEN [C]",
                              (Color){ 55, 65, 85, 255 }, (Color){ 80, 95, 125, 255 }, false)) {
                sim_clear_hits(&sim);
            }
            DrawText(TextFormat("Hits: %d", sim.hit_count), 196, 520, 16, SKYBLUE);

            if (params_changed) {
                sim_recompute_wave(&sim);
                sim_clear_hits(&sim);
            }

            DrawText("Camera: WASD + Q/E Move | Hold Right-Click to Look", 20, GetScreenHeight() - 30, 16, GRAY);
            DrawFPS(GetScreenWidth() - 100, 20);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}