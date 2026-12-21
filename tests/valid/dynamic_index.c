long buf[8];
long main() {
    long i = 0;
    while (i < 8) {
        buf[i] = 8 - i;
        i = i + 1;
    }
    i = 0;
    while (i < 8 && buf[i] != 0) {
        i = i + 1;
    }
    return i;
}
