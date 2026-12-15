#include "complex_numbers.h"
#include <math.h>

Complex complex_create(double re, double im) {
    Complex c = { re, im };
    return c;
}

Complex complex_from_polar(double r, double theta) {
    Complex c = { r * cos(theta), r * sin(theta) };
    return c;
}

Complex complex_add(Complex a, Complex b) {
    return complex_create(a.re + b.re, a.im + b.im);
}

Complex complex_sub(Complex a, Complex b) {
    return complex_create(a.re - b.re, a.im - b.im);
}

Complex complex_mul(Complex a, Complex b) {
    // (a + bi)(c + di) = (ac - bd) + (ad + bc)i
    return complex_create(
        a.re * b.re - a.im * b.im,
        a.re * b.im + a.im * b.re
    );
}

double complex_abs_sq(Complex a) {
    return a.re * a.re + a.im * a.im;
}

double complex_abs(Complex a) {
    return sqrt(complex_abs_sq(a));
}


