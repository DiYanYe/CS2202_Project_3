long g;
long next() {
    g = g + 1;
    return g;
}

long diff(long a, long b, long c, long d, long e, long f) {
    return a - b + c - d + e - f;
}

long main() {
    return diff(next(), next(), next(), next(), next(), next());
}
