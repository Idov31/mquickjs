#ifndef MQUICKJS_KERNEL_H
#define MQUICKJS_KERNEL_H

#ifndef NIDHOGG_SCRIPT_ENABLED
#include <inttypes.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#include "mquickjs.h"
#include "mquickjs_nidhogg_methods.h"

typedef JSValue MquickjsNidhoggDispatch(JSContext *ctx, void *opaque,
                                       MquickjsNidhoggMethod method, int argc,
                                       JSValue *argv);

typedef struct MquickjsKernelHost {
    MquickjsNidhoggDispatch *dispatch;
    void *opaque;
} MquickjsKernelHost;

extern const JSSTDLibraryDef mquickjs_kernel_stdlib;

#ifdef __cplusplus
}
#endif

#endif
