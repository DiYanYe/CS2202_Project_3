long buf[5];
long main() {
    buf[0] = -1;
    buf[2 + 2] = buf[0] - 1;
    return buf[4];
}
