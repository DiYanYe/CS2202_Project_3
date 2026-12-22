long g;
long next() {
    g = g + 1;
    return g;
}

long main() {
    return next() - next();
}
