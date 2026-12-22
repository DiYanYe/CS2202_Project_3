long main() {
    long i = 0;
    long s = 0;
    while (i < 4) {
        long j = i;
        while (j > 0) {
            s = s + j;
            j = j - 1;
        }
        i = i + 1;
    }
    return s;
}
