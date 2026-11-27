#include "basic_runtime.h"

#include "cw/program_api.h"
#define WORD(address) (*(volatile uint32_t *)(uintptr_t)(address))
#define BYTE(address) (*(volatile uint8_t *)(uintptr_t)(address))
static const uint32_t transient_words[]={0x8c0ae7f8,0x8c071dcc,0x8c0aed2c,0x8c0ae7fc,0x8c071dd0};
static const uint32_t sentinel=0x6badcafe;
static int engine_busy;
extern uintptr_t basic_execution_entry(void) __attribute__((weak));
extern int basic_native_compatible(void) __attribute__((weak));

int basic_os_supported(void)
{
    static const char version[]="02.00.0000";
    const volatile char *actual=(const volatile char *)(uintptr_t)0x80020020;
    unsigned i;
    if(basic_native_compatible)return basic_native_compatible();
    for(i=0;i<sizeof version;i++) if(actual[i]!=version[i]) return 0;
    return 1;
}

void basic_runtime_init(BasicRuntime *rt)
{
    if(rt) rt->busy=0;
}

int basic_runtime_active(void) { return engine_busy; }

int basic_payload_terminated(const uint8_t *tokens,size_t length)
{
    size_t i=0;
    if(!tokens||!basic_os_supported()) return 0;
    while(i<length) {
        uint8_t c=tokens[i++];
        if(!c) return 1;
        if(CW_IsLeadByte(c)) {
            if(i>=length) return 0;
            i++;
        }
    }
    return 0;
}


static int run_mode(BasicRuntime *rt,uint8_t *tokens,size_t length,BasicRunResult *out,int mode)
{
    uint32_t saved_words[sizeof transient_words/sizeof transient_words[0]];
    int saved47,saved_flags,native;
    uint8_t saved_cursor,*cursor;
    unsigned i;
    if(!out) return BASIC_BAD_INPUT;
    out->wrapper_status=BASIC_BAD_INPUT;
    out->native_return=0;out->token_offset=0xffffffffu;out->raw_tag=0;
    for(i=0;i<BASIC_VALUE_BYTES;i++) out->value[i]=0;
    if(!rt||!tokens||!length) return BASIC_BAD_INPUT;
    if(!basic_os_supported()) return out->wrapper_status=BASIC_WRONG_OS;
    if(rt->busy||engine_busy) return out->wrapper_status=BASIC_BUSY;
    if(!basic_payload_terminated(tokens,length)) return BASIC_BAD_INPUT;
    rt->busy=1;engine_busy=1;
    for(i=0;i<BASIC_WORKSPACE_BYTES;i++) rt->workspace[i]=0;
    /* Initialize text, colors and flags, then select the first output row. */
    CW_BasicOutput_Initialize(rt->workspace,1);
    *(uint32_t *)(void *)(rt->workspace+0x128)=1;
    for(i=0;i<BASIC_VALUE_BYTES;i++) rt->value[i]=0;
    for(i=0;i<8;i++) {
        rt->guard_before[i]=rt->guard_after[i]=sentinel;
        rt->value_before[i]=rt->value_after[i]=sentinel;
    }
    saved47=CW_GetSetupSetting(0x47);
    saved_flags=CW_Bkey_GetAllFlags();
    saved_cursor=BYTE(0x8c04dd4a);
    for(i=0;i<sizeof transient_words/sizeof transient_words[0];i++) saved_words[i]=WORD(transient_words[i]);
    cursor=tokens;
    native=CW_Runtime_BasicExecute(&cursor,mode,rt->value,rt->workspace);
    rt->last_native_cursor=(uintptr_t)cursor;
    /* Request the native low-color display on return. The application
 * restores the entering display mode when it exits. */
    CW_Graph_RequestLowColorDisplay(0);
    /* Restore temporaries before returning caller-owned workspaces. Shared
     * numeric variables are part of the program's effects and remain intact. */
    for(i=0;i<sizeof transient_words/sizeof transient_words[0];i++) WORD(transient_words[i])=saved_words[i];
    BYTE(0x8c04dd4a)=saved_cursor;
    CW_Bkey_SetAllFlags(saved_flags);
    CW_SetSetupSetting(0x47,saved47);
    out->native_return=native;
    out->raw_tag=((uint16_t)rt->value[0]<<8)|rt->value[1];
    for(i=0;i<BASIC_VALUE_BYTES;i++) out->value[i]=rt->value[i];
    out->token_offset=(uintptr_t)cursor>=(uintptr_t)tokens &&
        (uintptr_t)cursor<(uintptr_t)tokens+length ?
        (uint32_t)((uintptr_t)cursor-(uintptr_t)tokens):0xffffffffu;
    out->wrapper_status=BASIC_WRAPPER_OK;
    for(i=0;i<8;i++) if(rt->guard_before[i]!=sentinel||rt->guard_after[i]!=sentinel||
        rt->value_before[i]!=sentinel||rt->value_after[i]!=sentinel)
        out->wrapper_status=BASIC_WORKSPACE_CHANGED;
    rt->busy=0;engine_busy=0;
    return out->wrapper_status;
}

int basic_run(BasicRuntime *rt,uint8_t *tokens,size_t length,BasicRunResult *out)
{ return run_mode(rt,tokens,length,out,1); }
int basic_run_invocation(BasicRuntime *rt,uint8_t *tokens,size_t length,BasicRunResult *out)
{ return run_mode(rt,tokens,length,out,0); }

/* Freestanding memory helpers used by the compiler. */
void *memcpy(void *destination,const void *source,size_t size)
{
    uint8_t *d=destination;const uint8_t *s=source;
    size_t i;for(i=0;i<size;i++) d[i]=s[i];
    return destination;
}

void *memset(void *destination,int value,size_t size)
{
    uint8_t *d=destination;size_t i;
    for(i=0;i<size;i++) d[i]=(uint8_t)value;
    return destination;
}
