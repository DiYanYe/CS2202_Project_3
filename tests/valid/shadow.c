long x = 5;
long main() {
    long result = x;
    {
        long x = 10;
        {
            long x = -1;
            result = result + x;
        }
        result = result + x;
    }
    return result + x;
}
