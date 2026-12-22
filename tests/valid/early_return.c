long find(long x) {
    while (x < 10) {
        if (x == 7) {
            return x;
        }
        x = x + 1;
    }
    return -1;
}

long main() {
    return find(3) + find(8);
}
