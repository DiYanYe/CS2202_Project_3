long sub(long x, long y) {
    return x - y;
}

long main() {
    return sub(sub(33, 4), sub(7, sub(10, 3)));
}
