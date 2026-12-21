long g;
long buf[4];

long sum_to(long n) {
    long s = 0;
    long i = 0;
    while (i <= n) {
        s = s + i;
        i = i + 1;
    }
    return s;
}

long main() {
    long a = 5;
    buf[0] = sum_to(a);
    buf[1] = buf[0] * 2;
    g = buf[0] + buf[1];
    if (g > 40 && a != 0) {
        return g;
    }
    return 0;
}
