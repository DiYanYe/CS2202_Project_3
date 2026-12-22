long a;
long b;
long main() {
    a = 65536 * 65536;
    b = 65536l * 65536;
    return (9223372036854775807L * 3) + a;
}
