#include <ntddk.h>

#include "mquickjs_kernel.h"

extern "C" DRIVER_INITIALIZE DriverEntry;
static DRIVER_UNLOAD smoke_unload;

static void smoke_unload(PDRIVER_OBJECT)
{
}

static int interrupt_eval(JSContext *, void *opaque)
{
    *static_cast<bool *>(opaque) = true;
    return 1;
}

template <size_t Size>
static JSValue evaluate(JSContext *ctx, const char (&script)[Size])
{
    return JS_Eval(ctx, script, Size - 1, "kernel_smoke.js", JS_EVAL_RETVAL);
}

static bool run_smoke(JSContext *ctx)
{
    const JSValue invalid = evaluate(ctx, "var = ;");
    if (!JS_IsException(invalid) || !JS_HasException(ctx)) {
        return false;
    }
    JS_GetException(ctx);

    const JSValue result = evaluate(ctx,
        "var parsed = JSON.parse('{\"n\":9}');"
        "var bytes = new Uint8Array(1); bytes[0] = Math.sqrt(parsed.n);"
        "(/a+/.test('aa') && Date.now() > 0 && new Date(42).valueOf() === 42 && "
        "typeof load === 'undefined' && typeof setTimeout === 'undefined' && "
        "typeof clearTimeout === 'undefined' && "
        "typeof console === 'undefined' && typeof performance === 'undefined' && "
        "typeof print === 'undefined' && typeof gc === 'undefined' && "
        "typeof Nidhogg.protectUnprotectProcess === 'function') ? bytes[0] : -1;");
    int value;
    if (JS_IsException(result) || JS_ToInt32(ctx, &value, result) || value != 3) {
        return false;
    }

    bool interrupted = false;
    JS_SetContextOpaque(ctx, &interrupted);
    JS_SetInterruptHandler(ctx, interrupt_eval);
    const JSValue stopped = evaluate(ctx, "for (var i = 0; i < 20000; i++) {}");
    JS_SetInterruptHandler(ctx, nullptr);
    JS_SetContextOpaque(ctx, nullptr);
    return interrupted && JS_IsException(stopped) && JS_HasException(ctx);
}

extern "C" NTSTATUS DriverEntry(PDRIVER_OBJECT driver, PUNICODE_STRING)
{
    constexpr size_t arena_size = 64 * 1024;
    constexpr ULONG pool_tag = 'jQmM';
#pragma warning(push)
#pragma warning(disable : 4996)
    void *arena = ExAllocatePoolWithTag(NonPagedPoolNx, arena_size, pool_tag);
#pragma warning(pop)
    if (!arena) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    JSContext *ctx = JS_NewContext(arena, arena_size, &mquickjs_kernel_stdlib);
    const bool passed = ctx && run_smoke(ctx);
    if (ctx) {
        JS_FreeContext(ctx);
    }
    ExFreePoolWithTag(arena, pool_tag);

    if (!passed) {
        return STATUS_UNSUCCESSFUL;
    }
    driver->DriverUnload = smoke_unload;
    return STATUS_SUCCESS;
}
