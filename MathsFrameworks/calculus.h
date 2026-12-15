#ifndef CALCULUS_H
#define CALCULUS_H

#include <stdbool.h>

typedef double (*MathFunc1D)(double x, void *params);

// Composite Simpson's Rule numerical integration on [a, b] with n subintervals (n even)
double simpson_integrate(MathFunc1D f, double a, double b, int n, void *params);

// Central finite-difference derivative df/dx
double numerical_derivative(MathFunc1D f, double x, double h, void *params);

// True 2D double-slit intensity at screen point (x, y) integrating finite slit width & height
double double_slit_intensity_2d(double x, double y, double screen_dist,
                                double slit_sep, double slit_width, double slit_height,
                                double wavelength, bool observer_on, bool eraser_on);

#endif