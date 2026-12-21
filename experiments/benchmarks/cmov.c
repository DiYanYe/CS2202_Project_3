long threshold = 4;

long count(long limit) {
    long i = 0;
    long hits = 0;
    while (i < 128) {
        hits = hits + ((i & 7) < limit);
        i = i + 1;
    }
    return hits;
}

long main() {
    return count(threshold);
}
