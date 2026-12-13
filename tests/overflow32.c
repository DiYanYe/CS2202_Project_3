long main() {
    // 两个 int 相加先在 32 位内回绕，然后转换成 long。
    return 2147483647 + 1;
}
