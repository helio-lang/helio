#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_STEP 50
#define RADIUS_SQUARED 4.0

static bool all_digits(const char *text) {
    if (text[0] == '\0') return false;
    for (const char *p = text; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') return false;
    }
    return true;
}

static bool parse_decimal(const char *text, int64_t *value) {
    if (text[0] == '\0') return false;
    const char *p = text;
    bool negative = false;
    if (*p == '+' || *p == '-') {
        negative = (*p == '-');
        p++;
    }
    if (*p == '\0') return false;
    uint64_t magnitude = 0;
    uint64_t limit = negative ? (uint64_t)INT64_MAX + 1u : (uint64_t)INT64_MAX;
    for (; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') return false;
        uint64_t digit = (uint64_t)(*p - '0');
        if (magnitude > (limit - digit) / 10u) return false;
        magnitude = magnitude * 10u + digit;
    }
    if (negative) {
        if (magnitude == (uint64_t)INT64_MAX + 1u) {
            *value = INT64_MIN;
        } else {
            *value = -(int64_t)magnitude;
        }
    } else {
        *value = (int64_t)magnitude;
    }
    return true;
}

static bool remains_bounded(double real, double imag) {
    double z_real = 0.0;
    double z_imag = 0.0;
    double real_sq = 0.0;
    double imag_sq = 0.0;
    int step = 0;
    while (step < MAX_STEP && real_sq + imag_sq <= RADIUS_SQUARED) {
        z_imag = 2.0 * z_real * z_imag + imag;
        z_real = real_sq - imag_sq + real;
        real_sq = z_real * z_real;
        imag_sq = z_imag * z_imag;
        step++;
    }
    return real_sq + imag_sq <= RADIUS_SQUARED;
}

int main(int argc, char **argv) {
    uint64_t n = 4000u;
    if (argc > 1) {
        const char *argument = argv[1];
        int64_t parsed = 0;
        if (!parse_decimal(argument, &parsed)) {
            if (all_digits(argument)) {
                fprintf(stderr, "error: N out of range: %s\n", argument);
            } else {
                fprintf(stderr, "error: invalid N: %s\n", argument);
            }
            return 2;
        }
        if (parsed < 0) {
            fprintf(stderr, "error: invalid N: %s\n", argument);
            return 2;
        }
        n = (uint64_t)parsed;
    }

    uint64_t row_bytes = (n + 7u) / 8u;
    if (row_bytes != 0u && n > (uint64_t)SIZE_MAX / row_bytes) {
        fputs("allocation failed\n", stderr);
        return 1;
    }
    uint64_t image_bytes = row_bytes * n;
    uint8_t *pixels = malloc(image_bytes != 0u ? (size_t)image_bytes : 1u);
    if (pixels == NULL) {
        fputs("allocation failed\n", stderr);
        return 1;
    }

    double scale = 2.0 / (double)n;
    uint64_t offset = 0;
    for (uint64_t y = 0; y < n; y++) {
        double imag = (double)y * scale - 1.0;
        unsigned current = 0;
        unsigned used = 0;
        for (uint64_t x = 0; x < n; x++) {
            double real = (double)x * scale - 1.5;
            current <<= 1;
            if (remains_bounded(real, imag)) current |= 1u;
            used++;
            if (used == 8u) {
                pixels[offset++] = (uint8_t)current;
                current = 0;
                used = 0;
            }
        }
        if (used != 0u) {
            pixels[offset++] = (uint8_t)(current << (8u - used));
        }
    }

    printf("P4\n%llu %llu\n", (unsigned long long)n, (unsigned long long)n);
    if (image_bytes != 0u) fwrite(pixels, 1, (size_t)image_bytes, stdout);
    free(pixels);
    return 0;
}
