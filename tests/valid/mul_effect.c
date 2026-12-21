long calls;
long tick() {
    calls = calls + 1;
    return calls;
}

long main() {
    long a = tick() * 0;
    long b = tick() * 3;
    long c = 0 * tick();
    return a + b + c;
}
