long data[64];

long fill(long n) {
    long i = 0;
    long s = 0;
    while (i < n) {
        s = s + i;
        data[i] = s;
        i = i + 1;
    }
    return s;
}

long main() {
    return fill(64);
}
