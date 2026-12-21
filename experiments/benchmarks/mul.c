long seed = 7;

long scale(long x) {
    return x * 3 + 1;
}

long main() {
    long i = 0;
    long x = seed;
    while (i < 64) {
        x = scale(x);
        i = i + 1;
    }
    return x;
}
