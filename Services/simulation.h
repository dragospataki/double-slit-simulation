#ifndef SIMULATION_H
#define SIMULATION_H

#include <stdbool.h>
#include "../MathsFrameworks/linalg.h"

#define SCREEN_SAMPLES_X 400
#define SCREEN_SAMPLES_Y 80
#define SCREEN_SAMPLES   SCREEN_SAMPLES_X
#define MAX_PARTICLES    1500
#define MAX_SCREEN_HITS  12000

// High-resolution 2D grid for fine, smooth wave ripples
#define WAVE_GRID_X      160
#define WAVE_GRID_Z      160

typedef struct {
    double wavelength;
    double slit_separation;
    double slit_width;
    double slit_height;
    double screen_width;
    double screen_height;
    double source_z;
    double barrier_z;
    double screen_z;
    bool observer_on;
    bool quantum_eraser;
    bool wave_mode;
} SimConfig;

typedef struct {
    Vec3 pos;
    Vec3 vel;
    bool active;
} Particle;

typedef struct {
    SimConfig config;
    double time;
    double intensity[SCREEN_SAMPLES_X];
    double intensity_2d[SCREEN_SAMPLES_Y][SCREEN_SAMPLES_X];
    double cdf_2d[SCREEN_SAMPLES_Y * SCREEN_SAMPLES_X];
    double total_integral;
    double wave_field[WAVE_GRID_Z][WAVE_GRID_X];
    Particle particles[MAX_PARTICLES];
    Vec3 hits[MAX_SCREEN_HITS];
    int hit_count;
    int hit_write_idx;
} SimulationState;

void sim_init(SimulationState *sim);
void sim_recompute_wave(SimulationState *sim);
void sim_update(SimulationState *sim, double dt, int spawn_rate);
void sim_clear_hits(SimulationState *sim);

#endif