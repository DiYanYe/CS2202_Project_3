long x;
long main() {
    x = 20 - 3 - 4 * 2;
    return (x | 5 ^ 3 & 1) + (1 || 0 && !x) + (2 < 3 == 1);
}
