long high = 9223372036854775807L;
long low = -9223372036854775807L - 1L;
long main() {
    long x = high + 1;
    high = low - 1;
    low = -x;
    return x;
}
