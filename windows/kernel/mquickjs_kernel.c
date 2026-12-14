#include <ntddk.h>

#include "mquickjs_kernel.h"
#include "mquickjs_kernel_runtime.h"
#include "mquickjs_priv.h"

_Static_assert(sizeof(void *) == 8 && JSW == 8, "64-bit ROM layout required");

void mquickjs_kernel_fail_fast(void)
{
    __fastfail(FAST_FAIL_FATAL_APP_EXIT);
}

static int64_t kernel_date_ms(void)
{
    const int64_t unix_epoch_ms = INT64_C(11644473600000);
    LARGE_INTEGER system_time;

    KeQuerySystemTimePrecise(&system_time);
    return system_time.QuadPart / 10000 - unix_epoch_ms;
}

static JSValue js_date_constructor(JSContext *ctx, JSValue *this_val,
                                   int argc, JSValue *argv)
{
    double value;

    (void)this_val;
    argc &= ~FRAME_CF_CTOR;
    if (argc == 0) {
        value = (double)kernel_date_ms();
    } else if (argc == 1 && JS_IsNumber(ctx, argv[0])) {
        if (JS_ToNumber(ctx, &value, argv[0]))
            return JS_EXCEPTION;
    } else {
        return JS_ThrowTypeError(ctx, "unsupported Date() parameter");
    }
    return JS_NewDate(ctx, value);
}

static JSValue js_date_now(JSContext *ctx, JSValue *this_val, int argc,
                          JSValue *argv)
{
    (void)this_val;
    (void)argc;
    (void)argv;
    return JS_NewInt64(ctx, kernel_date_ms());
}

static JSValue js_nidhogg_dispatch(JSContext *ctx, JSValue *this_val, int argc,
                                   JSValue *argv, int magic)
{
    MquickjsKernelHost *host = (MquickjsKernelHost *)JS_GetContextOpaque(ctx);

    (void)this_val;
    if (!host || !host->dispatch || magic < 0 ||
        magic >= MQUICKJS_NIDHOGG_METHOD_COUNT)
        return JS_ThrowTypeError(ctx, "Nidhogg method unavailable");
    return host->dispatch(ctx, host->opaque, (MquickjsNidhoggMethod)magic,
                          argc, argv);
}

#include "mquickjs_kernel_stdlib.h"
