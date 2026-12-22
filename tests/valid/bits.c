long a = 4294967296;
long main() {
    long mask = ~7L;
    a = (a | 15) & mask;
    return a ^ -1L;
}
