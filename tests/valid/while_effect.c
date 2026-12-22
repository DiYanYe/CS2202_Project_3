long calls;
long more() {
    calls = calls + 1;
    return calls < 4;
}

long main() {
    long sum = 0;
    while (more()) {
        sum = sum + calls;
    }
    return sum;
}
