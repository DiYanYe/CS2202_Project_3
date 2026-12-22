long x;
long main() {
    x = -(-2147483647 - 1);
    return +x + ~(-1L);
}
