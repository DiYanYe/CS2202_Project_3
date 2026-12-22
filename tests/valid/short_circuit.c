long calls;
long tick() {
    calls = calls + 1;
    return calls;
}

long main() {
    long a = 0 && tick();
    long b = -1 || tick();
    long c = 1 && tick();
    long d = 0 || tick();
    long e = 0 & tick();
    return a + b + c + d + e;
}
