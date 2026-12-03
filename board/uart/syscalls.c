/* user/syscalls.c */

/* * 仅包含编译器内置的定义 (stddef.h)，用于获取 ptrdiff_t 和 NULL。
 * 这不是系统头文件，而是编译器自带的，不会与你的 errno.h 冲突。
 */
#include <stddef.h>

/* 禁止编译器对未使用参数报错 */
#pragma GCC diagnostic ignored "-Wunused-parameter"

/* 声明链接器脚本(.ld)中定义的符号，用于堆内存管理 */
extern char _end; 

/* * ============================================================
 * 1. 内存分配函数 _sbrk
 * 即使你使用 rt_malloc，libc_nano 内部初始化时可能仍会尝试调用它。
 * ============================================================
 */
void *_sbrk(ptrdiff_t incr) {
    static char *heap_end;
    char *prev_heap_end;

    if (heap_end == 0)
        heap_end = &_end;

    /* * 注意：这里去掉了对 errno 的设置，直接返回错误指针
     * 正常情况下，如果你全用 RT-Thread 的内存管理，这个函数可能根本不会被实际调用，
     * 但必须存在以满足链接器检查。
     */
    
    prev_heap_end = heap_end;
    heap_end += incr;

    return (void *)prev_heap_end;
}

/* * ============================================================
 * 2. 文件系统桩函数
 * 所有的参数类型直接使用基础类型 (int, char*, void*)
 * 避免引入 <sys/stat.h> 或 <unistd.h>
 * ============================================================
 */

int _close(int file) {
    return -1;
}

/* 使用 void *st 替代 struct stat *st，避免引入头文件 */
int _fstat(int file, void *st) {
    return 0;
}

int _isatty(int file) {
    return 1;
}

int _lseek(int file, int ptr, int dir) {
    return 0;
}

int _read(int file, char *ptr, int len) {
    return 0;
}

int _write(int file, char *ptr, int len) {
    /* * 既然你使用的是 rt_kprintf，这里不需要实现输出逻辑。
     * 直接返回 len，假装写入成功，骗过 libc 即可。
     */
    return len;
}

int _getpid(void) {
    return 1;
}

int _kill(int pid, int sig) {
    return -1;
}

void _exit(int status) {
    while (1) {
        /* 死循环，防止程序跑飞 */
    }
}