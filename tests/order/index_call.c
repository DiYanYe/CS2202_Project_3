long g;
long next() {
    g = g + 1;
    return g;
}

long buf[3];
long main() {
    buf[next()] = next();
    return buf[1];
}
