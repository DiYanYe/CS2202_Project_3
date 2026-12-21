long data[32];
long seed = 5;

long update(long x, long factor) {
    return x * factor + 3;
}

long main() {
    long i = 0;
    long x = seed;
    long count = 0;
    while (i < 32) {
        x = update(x, 7);
        data[i] = x * 3;
        count = count + (data[i] < 0);
        i = i + 1;
    }
    return count;
}
