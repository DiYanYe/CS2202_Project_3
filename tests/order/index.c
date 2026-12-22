long g;
long next() {
    g = g + 1;
    return g;
}

long buf[2];
long main() {
    buf[g] = next();
    return buf[0];
}
