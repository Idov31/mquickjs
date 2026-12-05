#ifndef MQUICKJS_KERNEL_RUNTIME_H
#define MQUICKJS_KERNEL_RUNTIME_H

__declspec(noreturn) void mquickjs_kernel_fail_fast(void);

#define abort() mquickjs_kernel_fail_fast()

#endif
