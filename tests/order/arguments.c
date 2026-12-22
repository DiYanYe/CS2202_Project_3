long g;
long next() {
    g = g + 1;
    return g;
}

long sub(long a, long b) {
    return a - b;
}

long main() {
    return sub(next(), next());
}
