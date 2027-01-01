#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int64_t checksum;
    int64_t longest;
} FlipSummary;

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

static FlipSummary summarize(uint64_t n) {
    FlipSummary summary = {0, 0};
    if (n < 2) return summary;
    if (n > SIZE_MAX / sizeof(uint64_t)) {
        fputs("allocation failed\n", stderr);
        exit(1);
    }

    uint64_t *stack = malloc((size_t)n * sizeof(*stack));
    uint64_t *permutation = malloc((size_t)n * sizeof(*permutation));
    uint64_t *factoradic = malloc((size_t)n * sizeof(*factoradic));
    if (stack == NULL || permutation == NULL || factoradic == NULL) {
        free(stack);
        free(permutation);
        free(factoradic);
        fputs("allocation failed\n", stderr);
        exit(1);
    }

    for (uint64_t i = 0; i < n; i++) permutation[i] = i;

    int64_t checksum = 0;
    int64_t longest = 0;
    int sign = 1;
    uint64_t active = n;

    for (;;) {
        for (; active > 1; active--) factoradic[active - 1] = active;
        for (uint64_t i = 0; i < n; i++) stack[i] = permutation[i];

        int64_t flips = 0;
        for (;;) {
            uint64_t top = stack[0];
            if (top == 0) break;
            uint64_t left = 0;
            uint64_t right = top;
            while (left < right) {
                uint64_t saved = stack[left];
                stack[left] = stack[right];
                stack[right] = saved;
                left++;
                right--;
            }
            flips++;
        }

        if (flips > longest) longest = flips;
        checksum += sign * flips;
        sign = -sign;

        for (;;) {
            if (active == n) {
                free(stack);
                free(permutation);
                free(factoradic);
                summary.checksum = checksum;
                summary.longest = longest;
                return summary;
            }
            uint64_t first = permutation[0];
            for (uint64_t i = 0; i < active; i++) {
                permutation[i] = permutation[i + 1];
            }
            permutation[active] = first;
            factoradic[active]--;
            if (factoradic[active] > 0) break;
            active++;
        }
    }
}

int main(int argc, char **argv) {
    uint64_t n = 10u;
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

    FlipSummary summary = summarize(n);
    printf("%lld\nPfannkuchen(%llu) = %lld\n",
           (long long)summary.checksum,
           (unsigned long long)n,
           (long long)summary.longest);
    return 0;
}
