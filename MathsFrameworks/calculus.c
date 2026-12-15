#include "calculus.h"
#include "complex_numbers.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

double simpson_integrate(MathFunc1D f, double a, double b, int n, void *params) {
    if (n <= 0) return 0.0;
    if (n % 2 != 0) n++;

    double h = (b - a) / (double)n;
    double sum = f(a, params) + f(b, params);

    for (int i = 1; i < n; i++) {
        double x = a + i * h;
        sum += (i % 2 == 0 ? 2.0 : 4.0) * f(x, params);
    }
    return (h / 3.0) * sum;
}

double numerical_derivative(MathFunc1D f, double x, double h, void *params) {
    if (h <= 0.0) h = 1e-5;
    return (f(x + h, params) - f(x - h, params)) / (2.0 * h);
}

// Helper: sinc(u) = sin(u)/u with smooth limit at 0
static double sinc_unnorm(double u) {
    if (fabs(u) < 1e-7) return 1.0;
    return sin(u) / u;
}

double double_slit_intensity_2d(double x, double y, double screen_dist,
                                double slit_sep, double slit_width, double slit_height,
                                double wavelength, bool observer_on, bool eraser_on) {
    if (wavelength <= 1e-9 || screen_dist <= 1e-9) return 0.0;

    double k = (2.0 * M_PI) / wavelength;

    // Exact 3D path lengths from each slit center to detector point (x, y, screen_dist)
    double x1 = -slit_sep * 0.5;
    double x2 =  slit_sep * 0.5;
    double r1 = sqrt((x - x1) * (x - x1) + y * y + screen_dist * screen_dist);
    double r2 = sqrt((x - x2) * (x - x2) + y * y + screen_dist * screen_dist);

    // 2D Fraunhofer/Fresnel single-slit diffraction envelope across BOTH width (x) and height (y)
    double sin_theta_x = x / sqrt(x * x + screen_dist * screen_dist);
    double sin_theta_y = y / sqrt(y * y + screen_dist * screen_dist);

    double beta_x = (M_PI * slit_width  * sin_theta_x) / wavelength;
    double beta_y = (M_PI * slit_height * sin_theta_y) / wavelength;

    double env_x = sinc_unnorm(beta_x);
    double env_y = sinc_unnorm(beta_y);
    double envelope_amp = env_x * env_y;

    // Complex wave amplitudes from Slit 1 and Slit 2
    Complex psi1 = complex_from_polar(envelope_amp / sqrt(r1), k * r1);
    Complex psi2 = complex_from_polar(envelope_amp / sqrt(r2), k * r2);

    // Visibility V: 1.0 when unobserved OR when Quantum Eraser scrambles which-way tags; 0.0 when observed
    bool coherent = (!observer_on) || (observer_on && eraser_on);

    if (coherent) {
        // Quantum superposition: I = |psi1 + psi2|^2
        Complex total = complex_add(psi1, psi2);
        // Normalize so center peak I(0,0) ~ 4.0
        return complex_abs_sq(total) * screen_dist;
    } else {
        // Which-way measurement destroys cross-term: I = |psi1|^2 + |psi2|^2
        return (complex_abs_sq(psi1) + complex_abs_sq(psi2)) * screen_dist;
    }
}