#include "frontend.h"
#include "codegen.h"

#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>

static bool file_info(const char *path, BY_HANDLE_FILE_INFORMATION *info)
{
    HANDLE h = CreateFileA(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return false;
    bool ok = GetFileInformationByHandle(h, info);
    CloseHandle(h);
    return ok;
}

static bool same_file(const char *src, const char *dst)
{
    BY_HANDLE_FILE_INFORMATION a, b;
    return file_info(src, &a) && file_info(dst, &b) &&
           a.dwVolumeSerialNumber == b.dwVolumeSerialNumber &&
           a.nFileIndexHigh == b.nFileIndexHigh && a.nFileIndexLow == b.nFileIndexLow;
}
#else
#include <sys/stat.h>

static bool same_file(const char *src, const char *dst)
{
    struct stat a, b;
    return stat(src, &a) == 0 && stat(dst, &b) == 0 &&
           a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}
#endif

static bool parse_mode(const char *mode, CodegenOptions *opts)
{
    if (!strcmp(mode, "-O1"))
        opts->opt_mul = opts->opt_loop = opts->opt_cmov = true;
    else if (!strcmp(mode, "--opt=mul"))
        opts->opt_mul = true;
    else if (!strcmp(mode, "--opt=loop"))
        opts->opt_loop = true;
    else if (!strcmp(mode, "--opt=cmov"))
        opts->opt_cmov = true;
    else
        return !strcmp(mode, "-O0");
    return true;
}

int main(int argc, char **argv)
{
    CodegenOptions opts = {0};
    int i = 1;
    if (argc > 1 && argv[i][0] == '-') {
        if (!parse_mode(argv[i], &opts)) {
            fprintf(stderr, "未知模式 %s\n", argv[i]);
            return 2;
        }
        ++i;
    }
    if (argc != i + 3 || strcmp(argv[i+1], "-o") ||
        !*argv[i] || !*argv[i+2] || argv[i][0] == '-' || argv[i+2][0] == '-') {
        fprintf(stderr, "用法: minicc [模式] input.c -o output.ys\n");
        return 2;
    }
    const char *src = argv[i], *dst = argv[i+2];
    if (!strcmp(src, dst) || same_file(src, dst)) {
        fprintf(stderr, "%s 与输入文件指向同一文件\n", dst);
        return 2;
    }
    Ast *program = minic_parse(src);
    if (!program)
        return 1;
    int result = y86_generate(program, src, dst, &opts);
    ast_free(program);
    return result;
}
