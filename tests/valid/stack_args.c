long combine(long a, long b, long c, long d, long e, long f, long g) {
    return a - b + c - d + e - f - g;
}

long main() {
    long x = combine(1, 2, 4, 8, 16, 32, 64);
    return combine(x, 2, 4, 8, combine(1, 2, 3, 4, 5, 6, 7), 20, 30);
}
