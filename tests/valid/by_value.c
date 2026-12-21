long g;
long change(long x) {
    x = x + 7;
    g = x;
    return x;
}

long main() {
    long x = 5;
    change(x);
    return x;
}
