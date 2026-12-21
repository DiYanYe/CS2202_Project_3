long pass(long x) {
    return x;
}

long main() {
    return pass(2147483647 + 2) - (2147483648 + 1);
}
