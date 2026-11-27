#ifndef CG100_BASIC_RUNTIME_H
#define CG100_BASIC_RUNTIME_H
#include <stddef.h>
#include <stdint.h>

/* All modules must use the same BASIC_WORKSPACE_BYTES value.
 * The application build reserves 0x1000 bytes for the execution workspace. */
#ifndef BASIC_WORKSPACE_BYTES
#define BASIC_WORKSPACE_BYTES 0x48000u
#endif
#define BASIC_VALUE_BYTES 24u

typedef struct {
    uint32_t guard_before[8];
    uint8_t workspace[BASIC_WORKSPACE_BYTES];
    uint32_t guard_after[8];
    uint32_t value_before[8];
    uint8_t value[BASIC_VALUE_BYTES];
    uint32_t value_after[8];
    int busy;
    uintptr_t last_native_cursor; /* Address only; not an owned/long-lived buffer. */
} BasicRuntime;

typedef struct {
    int wrapper_status;
    int native_return;
    uint32_t token_offset;
    uint16_t raw_tag;
    uint8_t value[BASIC_VALUE_BYTES];
} BasicRunResult;

typedef char BasicRunResult_size_check[(sizeof(BasicRunResult)==40)?1:-1];

enum { BASIC_WRAPPER_OK=0, BASIC_BAD_INPUT=-1, BASIC_WRONG_OS=-2,
       BASIC_WORKSPACE_CHANGED=-3, BASIC_BUSY=-4, BASIC_HEAP_STATE=-5 };

int basic_os_supported(void);
int basic_runtime_active(void);
/* Recognizes the terminator at native token boundaries, including F7 00. */
int basic_payload_terminated(const uint8_t *tokens,size_t length);
void basic_runtime_init(BasicRuntime *runtime);
/* tokens must be writable and NUL-terminated within length. Native variable
 * changes have normal OS lifetime; wrapper restores temporary execution state.
 * The recovered raw value layout is intentionally not exposed as CW_MathValue. */
int basic_run(BasicRuntime *runtime, uint8_t *tokens, size_t length,
              BasicRunResult *result);
/* Native mode 0 accepts a synthetic Prog invocation and starts its named main
 * program at the original OS call depth. Prefer basic_run_named to constructing it. */
int basic_run_invocation(BasicRuntime *runtime,uint8_t *tokens,size_t length,
                         BasicRunResult *result);
#endif
