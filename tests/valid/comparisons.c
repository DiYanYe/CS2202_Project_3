long a = -9223372036854775807L - 1;
long b = 9223372036854775807L;
long flags[6];
long main() {
    flags[0] = a < b;
    flags[1] = b <= a;
    flags[2] = b > a;
    flags[3] = a >= a;
    flags[4] = b == a;
    flags[5] = b != a;
    return (a < b) - (b < a);
}
