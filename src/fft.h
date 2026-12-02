#pragma once

#include <QVector>
#include <cmath>
#include <complex>
#include <utility>

// An in-place radix-2 FFT; the size must be a power of two.
inline void fft(QVector<std::complex<float>> &data) {
    const int n = data.size();
    for (int i = 1, j = 0; i < n; ++i) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(data[i], data[j]);
    }
    for (int length = 2; length <= n; length <<= 1) {
        const float angle = -2 * float(M_PI) / length;
        const std::complex<float> step(std::cos(angle), std::sin(angle));
        for (int i = 0; i < n; i += length) {
            std::complex<float> w(1);
            for (int k = 0; k < length / 2; ++k) {
                const std::complex<float> even = data[i + k];
                const std::complex<float> odd = data[i + k + length / 2] * w;
                data[i + k] = even + odd;
                data[i + k + length / 2] = even - odd;
                w *= step;
            }
        }
    }
}
