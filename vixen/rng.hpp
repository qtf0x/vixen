/**
 * CSCI 423 ~ Computer Simulation
 * Random Number Generation Library
 * Author: Vincent Marias <vmarias@mines.edu>
 */

#ifndef CSCI_423_RNG_HPP
#define CSCI_423_RNG_HPP

#include <iostream>
#include <istream>
#include <limits>
#include <memory>
#include <random>

#include <cassert>
#include <cmath>
#include <cstdint>

namespace rng {

static std::mt19937_64 engine(std::random_device{}());
static std::shared_ptr<std::istream> stream;

#ifdef RNG_USE_STREAM
static void PutStream(std::shared_ptr<std::istream> in) { stream = in; }
#else
static void PutSeed(std::mt19937_64::result_type seed) { engine.seed(seed); }
#endif

static inline double Random(void) {
#ifdef RNG_USE_STREAM
    double result = 0.0;
    if (*stream >> result) {
        return result;
    } else {
        exit(1);
    }
#else
    const auto result = std::generate_canonical<double, 64>(engine);
    return result == 0.0 ? std::numeric_limits<double>::min() : result;
#endif
}

static inline double Uniform(const double a, const double b) {
    assert(a < b);
    return a + (b - a) * Random();
}

static inline uint32_t Equilikely(const uint32_t a, const uint32_t b) {
    assert(a <= b);
    return a + static_cast<uint32_t>(std::floor((b - a + 1) * Random()));
}

static inline double cdfExponential(const double x, const double mu) {
    assert(x > 0.0 and mu > 0.0);
    return 1.0 - std::exp((-x) / mu);
}

static inline double Exponential(const double mu) {
    assert(mu > 0.0);
    return -mu * std::log(1.0 - Random());
}

static inline double Exponential(const double mu, const double u) {
    assert(mu > 0.0);
    assert(u > 0.0);
    assert(u < 1.0);
    return (-mu) * std::log(1.0 - u);
}

static inline double Exponential2(const double mu) {
    assert(mu > 0.0);
    return -mu * std::log(Random());
}

static inline double pmfGeometric(const uint32_t x, const double p) {
    assert(0.0 < p and p < 1.0);
    return std::pow(p, static_cast<double>(x)) * (1.0 - p);
}

static inline double cdfGeometric(const uint32_t x, const double p) {
    assert(0.0 < p and p < 1.0);
    return 1 - std::pow(p, static_cast<double>(x + 1));
}

static inline uint32_t Geometric(const double p) {
    assert(0.0 < p and p < 1.0);
    return static_cast<uint32_t>(
        std::floor(std::log(1.0 - Random()) / std::log(p)));
}

static inline bool Bernoulli(const double p) {
    assert(0.0 < p and p < 1.0);
    return Random() >= 1.0 - p;
}

} // namespace rng

#endif // CSCI_423_RNG_HPP
