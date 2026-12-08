#pragma once

#include <cmath>
#include <complex>
#include <cstdarg>
#include <cstdio>
#include <string>

constexpr double PI = 3.14159265358979323846;

inline std::string format(const char* fmt, ...) {
    char buf[512];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof buf, fmt, args);
    va_end(args);
    return buf;
}

// Single-frequency DFT: accumulate samples, read the complex amplitude at omega.
struct Phasor {
    double omega;
    std::complex<double> sum = 0.0;
    int count = 0;
    void add(double value, double t) {
        sum += value * std::polar(1.0, -omega * t);
        ++count;
    }
    double amplitude() const { return 2.0 * std::abs(sum) / count; }
};

// Derivative-of-Gaussian current: broadband, centred on omega = 1 / tau, no DC (no charge left behind).
inline double gaussian_pulse(double t, double tau, double t0) {
    const double s = (t - t0) / tau;
    return -s * std::exp(-0.5 * s * s);
}
