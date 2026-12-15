#ifndef COMPLEX_H
#define COMPLEX_H

typedef struct {
    double re; // Real part (a)
    double im; // Imaginary part (b)
} Complex;

// Create a complex number: a + bi
Complex complex_create(double re, double im);

// Euler's formula: r * (cos(theta) + i * sin(theta))
Complex complex_from_polar(double r, double theta);

// Addition & Subtraction (used for wave superposition)
Complex complex_add(Complex a, Complex b);
Complex complex_sub(Complex a, Complex b);

// Multiplication (used for phase shifts)
Complex complex_mul(Complex a, Complex b);

// Squared magnitude |z|^2 = a^2 + b^2 (converts wave amplitude to intensity)
double complex_abs_sq(Complex a);

// Magnitude |z| = sqrt(a^2 + b^2)
double complex_abs(Complex a);

#endif