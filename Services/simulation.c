#include "simulation.h"
#include "../MathsFrameworks/complex_numbers.h"
#include "../MathsFrameworks/calculus.h"
#include <stdlib.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double intensity_centerline_x(double x, void *params) {
    const SimConfig *cfg = (const SimConfig *)params;
    double dz = cfg->screen_z - cfg->barrier_z;
    return double_slit_intensity_2d(x, 0.0, dz, cfg->slit_separation, cfg->slit_width,
                                    cfg->slit_height, cfg->wavelength, cfg->observer_on, cfg->quantum_eraser);
}

static double random_unit(void) {
    return (double)rand() / (double)RAND_MAX;
}

// Sample a true 2D (x, y) impact point from the joint probability distribution P(x, y)
static Vec3 sample_screen_2d(const SimulationState *sim) {
    double u = random_unit();
    int total_cells = SCREEN_SAMPLES_X * SCREEN_SAMPLES_Y;

    // Binary search the 2D CDF in O(log N) time!
    int lo = 0, hi = total_cells - 1;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (sim->cdf_2d[mid] < u) lo = mid + 1;
        else hi = mid;
    }

    int iy = lo / SCREEN_SAMPLES_X;
    int ix = lo % SCREEN_SAMPLES_X;

    double half_w = sim->config.screen_width * 0.5;
    double half_h = sim->config.screen_height * 0.5;
    double dx = sim->config.screen_width  / (SCREEN_SAMPLES_X - 1);
    double dy = sim->config.screen_height / (SCREEN_SAMPLES_Y - 1);

    // Sub-cell jitter so particles don't align to grid lines
    double x = -half_w + (ix + (random_unit() - 0.5)) * dx;
    double y = 1.15 + (-half_h + (iy + (random_unit() - 0.5)) * dy);

    if (y < 0.12) y = 0.12;
    if (y > 2.18) y = 2.18;

    return vec3_create(x, y, sim->config.screen_z);
}

void sim_init(SimulationState *sim) {
    sim->config.wavelength      = 0.35;
    sim->config.slit_separation = 2.10;
    sim->config.slit_width      = 0.75;
    sim->config.slit_height     = 1.10;
    sim->config.screen_width    = 8.40;
    sim->config.screen_height   = 2.10;
    sim->config.source_z        = -6.0;
    sim->config.barrier_z       = -1.5;
    sim->config.screen_z        =  4.5;
    sim->config.observer_on     = false;
    sim->config.quantum_eraser  = false;
    sim->config.wave_mode       = true;
    sim->time                   = 0.0;

    for (int i = 0; i < MAX_PARTICLES; i++) {
        sim->particles[i].active = false;
    }
    sim_clear_hits(sim);
    sim_recompute_wave(sim);
}

void sim_clear_hits(SimulationState *sim) {
    sim->hit_count = 0;
    sim->hit_write_idx = 0;
}

void sim_recompute_wave(SimulationState *sim) {
    double half_w = sim->config.screen_width * 0.5;
    double half_h = sim->config.screen_height * 0.5;
    double dz     = sim->config.screen_z - sim->config.barrier_z;

    // 1. Centerline integral via Simpson's Rule
    sim->total_integral = simpson_integrate(intensity_centerline_x, -half_w, half_w, 200, &sim->config);
    if (sim->total_integral <= 1e-12) sim->total_integral = 1.0;

    double dx = sim->config.screen_width  / (SCREEN_SAMPLES_X - 1);
    double dy = sim->config.screen_height / (SCREEN_SAMPLES_Y - 1);

    for (int ix = 0; ix < SCREEN_SAMPLES_X; ix++) {
        double x = -half_w + ix * dx;
        sim->intensity[ix] = intensity_centerline_x(x, &sim->config);
    }

    // 2. Full 2D probability distribution across (X, Y)
    double running_sum = 0.0;
    int idx = 0;
    for (int iy = 0; iy < SCREEN_SAMPLES_Y; iy++) {
        double y = -half_h + iy * dy;
        for (int ix = 0; ix < SCREEN_SAMPLES_X; ix++) {
            double x = -half_w + ix * dx;
            double val = double_slit_intensity_2d(x, y, dz,
                                                  sim->config.slit_separation,
                                                  sim->config.slit_width,
                                                  sim->config.slit_height,
                                                  sim->config.wavelength,
                                                  sim->config.observer_on,
                                                  sim->config.quantum_eraser);
            sim->intensity_2d[iy][ix] = val;
            running_sum += val;
            sim->cdf_2d[idx++] = running_sum;
        }
    }

    if (running_sum > 1e-12) {
        for (int i = 0; i < SCREEN_SAMPLES_X * SCREEN_SAMPLES_Y; i++) {
            sim->cdf_2d[i] /= running_sum;
        }
    }
}

static void update_wave_field(SimulationState *sim) {
    double k = (2.0 * M_PI) / sim->config.wavelength;
    double omega = 6.0;
    double half_w = sim->config.screen_width * 0.5;
    double z_min = sim->config.source_z;
    double z_max = sim->config.screen_z;

    Vec3 source = vec3_create(0.0, 0.0, sim->config.source_z);
    Vec3 slit1  = vec3_create(-sim->config.slit_separation * 0.5, 0.0, sim->config.barrier_z);
    Vec3 slit2  = vec3_create( sim->config.slit_separation * 0.5, 0.0, sim->config.barrier_z);

    double r_src_to_slit = vec3_distance(source, slit1);
    bool coherent = (!sim->config.observer_on) || (sim->config.observer_on && sim->config.quantum_eraser);

    for (int iz = 0; iz < WAVE_GRID_Z; iz++) {
        double z = z_min + ((z_max - z_min) * iz) / (WAVE_GRID_Z - 1);

        for (int ix = 0; ix < WAVE_GRID_X; ix++) {
            double x = -half_w + (sim->config.screen_width * ix) / (WAVE_GRID_X - 1);
            Vec3 pt = vec3_create(x, 0.0, z);

            if (z < sim->config.barrier_z) {
                double r = vec3_distance(source, pt);
                double amp = 1.0 / (1.0 + 0.35 * r);
                Complex psi = complex_from_polar(amp, k * r - omega * sim->time);
                sim->wave_field[iz][ix] = psi.re;
            } else {
                double r1 = vec3_distance(slit1, pt);
                double r2 = vec3_distance(slit2, pt);

                double amp1 = 1.0 / (1.0 + 0.45 * r1);
                double amp2 = 1.0 / (1.0 + 0.45 * r2);

                Complex psi1 = complex_from_polar(amp1, k * (r_src_to_slit + r1) - omega * sim->time);
                Complex psi2 = complex_from_polar(amp2, k * (r_src_to_slit + r2) - omega * sim->time);

                if (!coherent) {
                    sim->wave_field[iz][ix] = 0.5 * (psi1.re + psi2.re);
                } else {
                    Complex total = complex_add(psi1, psi2);
                    sim->wave_field[iz][ix] = total.re * 0.65;
                }
            }
        }
    }
}

static void spawn_particle(SimulationState *sim) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!sim->particles[i].active) {
            int slit_idx = (rand() % 2 == 0) ? -1 : 1;
            double sx = slit_idx * (sim->config.slit_separation * 0.5);
            double sy = 1.15 + (random_unit() - 0.5) * sim->config.slit_height;

            Vec3 start = vec3_create(sx, sy, sim->config.barrier_z);
            Vec3 dest  = sample_screen_2d(sim);
            Vec3 dir   = vec3_normalize(vec3_sub(dest, start));

            sim->particles[i].pos    = start;
            sim->particles[i].vel    = vec3_scale(dir, 5.5);
            sim->particles[i].active = true;
            return;
        }
    }
}

void sim_update(SimulationState *sim, double dt, int spawn_rate) {
    sim->time += dt;

    if (sim->config.wave_mode) {
        update_wave_field(sim);
        return;
    }

    for (int s = 0; s < spawn_rate; s++) {
        spawn_particle(sim);
    }

    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!sim->particles[i].active) continue;

        sim->particles[i].pos = vec3_add(sim->particles[i].pos, vec3_scale(sim->particles[i].vel, dt));

        if (sim->particles[i].pos.z >= sim->config.screen_z) {
            sim->particles[i].pos.z = sim->config.screen_z - 0.02;
            sim->hits[sim->hit_write_idx] = sim->particles[i].pos;
            sim->hit_write_idx = (sim->hit_write_idx + 1) % MAX_SCREEN_HITS;
            if (sim->hit_count < MAX_SCREEN_HITS) sim->hit_count++;

            sim->particles[i].active = false;
        }
    }
}