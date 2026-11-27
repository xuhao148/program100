#include "basic_session.h"
#include "cw/program_api.h"
#define GRAPH_BYTES 0x58000u
#define SCREEN_BYTES (384u*192u*2u)
#define SESSION_BYTES (GRAPH_BYTES+SCREEN_BYTES+128u)
static const uintptr_t graph_words[]={0x8c075e84,0x8c075e88,0x8c075e8c,0x8c075e90,0x8c075e9c,0x8c075ea0,0x8c075ea4};
static BasicSession *owner;
static uint16_t *screen_backup;
static int screen_saved;
extern int basic_native_prepare(uintptr_t,uintptr_t) __attribute__((weak));
extern int basic_native_check(void) __attribute__((weak));
/* Memory allocation diagnostics: arena, aligned range, graphics buffer and heap. */
uint32_t basic_memory_report[12];
static int begin_area(BasicSession *s,uintptr_t start,uintptr_t end)
{
    unsigned i;uintptr_t aligned=(start+31u)&~(uintptr_t)31u;uint32_t *before,*after;
    if(!s||end<=start||aligned<start||aligned>end||end-aligned<SESSION_BYTES)return BASIC_BAD_INPUT;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    if(owner||basic_runtime_active())return BASIC_BUSY;
    basic_runtime_init(&s->runtime);
    /* One session-owned screen backup, followed by the graphics backing area.
     * Each has separate 32-byte guards; runtime code follows the graphics. */
    screen_backup=(uint16_t *)(aligned+32u);screen_saved=0;
    before=(uint32_t *)aligned;after=(uint32_t *)(aligned+32u+SCREEN_BYTES);
    for(i=0;i<8;i++)before[i]=after[i]=0x6badcafe;
    s->graph=(uint8_t *)(aligned+SCREEN_BYTES+96u);
    before=(uint32_t *)(void *)(s->graph-32);after=(uint32_t *)(void *)(s->graph+GRAPH_BYTES);
    for(i=0;i<GRAPH_BYTES;i++)s->graph[i]=0;
    for(i=0;i<8;i++){s->guard_before[i]=s->guard_after[i]=0x6badcafe;before[i]=after[i]=0x6badcafe;}
    for(i=0;i<sizeof graph_words/sizeof graph_words[0];i++)s->saved_graph_words[i]=*(volatile uint32_t *)graph_words[i];
    CW_Graph_SetAuxiliaryBuffer(s->graph+0x3d000);
    CW_Graph_SetMainBuffer(s->graph);
    CW_Graph_SetSecondaryBuffer(s->graph+0x4f000);
    *(volatile uint32_t *)(uintptr_t)0x8c075ea0=1;
    basic_memory_report[0]=(uint32_t)start;basic_memory_report[1]=(uint32_t)end;
    basic_memory_report[2]=(uint32_t)aligned;basic_memory_report[3]=(uint32_t)(uintptr_t)s->graph;
    basic_memory_report[4]=(uint32_t)(uintptr_t)(s->graph+GRAPH_BYTES+32);
    basic_memory_report[8]=(uint32_t)(uintptr_t)screen_backup;
    basic_memory_report[9]=SCREEN_BYTES;
    basic_memory_report[10]=(uint32_t)(uintptr_t)(screen_backup+SCREEN_BYTES/2u)+32u;
    basic_memory_report[11]=0;
    s->active=1;owner=s;return 0;
}
int basic_session_begin_mpm(BasicSession *s,const uint32_t *info)
{
    uintptr_t start=0,end=0;unsigned i,seen=0;int terminated=0;
    if(!info)return BASIC_BAD_INPUT;
    /* MPM1.1: terminated tag/value pairs; format1, free-start10, free-end11.
     * Do not infer unused physical RAM when the loader provides no arena. */
    for(i=0;i<32;){uint32_t tag=info[i++],value;if(!tag){terminated=1;break;}if(i==32)return BASIC_BAD_INPUT;value=info[i++];
        if(tag==1){if((seen&1)||value!=1)return BASIC_BAD_INPUT;seen|=1;}
        else if(tag==0x10){if(seen&2)return BASIC_BAD_INPUT;start=value;seen|=2;}
        else if(tag==0x11){if(seen&4)return BASIC_BAD_INPUT;end=value;seen|=4;}
    }
    if(!terminated||seen!=7||start<0x8c200000u||end>0x8d000000u||end<=start)return BASIC_BAD_INPUT;
    if(end-start<SESSION_BYTES||((start+31u)&~(uintptr_t)31u)>end||end-((start+31u)&~(uintptr_t)31u)<SESSION_BYTES)return BASIC_BAD_INPUT;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    /* OS2.00 sbrk (80251F3C) permits the ordinary heap through8C240000,
     * or8C4F0000 when the current heap class matches8C0AFE28. MPM's
     * advertised arena overlaps that ordinary heap at its low end. */
    {uintptr_t advertised=start,heap_end,heap_break=*(volatile uint32_t *)(uintptr_t)0x8c0a04cc;int heap_class=CW_GetHeapAllocationClass(),rc;
     heap_end=heap_class==(int)*(volatile uint16_t *)(uintptr_t)0x8c0afe28?0x8c4f0000u:0x8c240000u;
     if(heap_break<0x8c1e0000u||heap_break>0x8d000000u)return BASIC_BAD_INPUT;
     /* The loader can leave Python's heap above the current allocator limit.
      * A native app switch repairs this state; reject before using the arena. */
     if(heap_break>heap_end)return BASIC_HEAP_STATE;
     if(start<heap_end)start=heap_end;
     if(start<heap_break)start=heap_break;
     rc=begin_area(s,start,end);
     if(!rc&&basic_native_prepare){rc=basic_native_prepare((uintptr_t)s->graph+GRAPH_BYTES+32u,end);if(rc){basic_session_end(s);return rc;}}
     if(!rc){basic_memory_report[0]=(uint32_t)advertised;basic_memory_report[5]=(uint32_t)heap_class;basic_memory_report[6]=(uint32_t)heap_end;basic_memory_report[7]=(uint32_t)heap_break;}
     return rc;}

}
int basic_session_begin(BasicSession *s)
{
    /* Fallback storage for callers without MPM loadinfo. Unused sections
 * are discarded from the application build. */
    static uint8_t fallback[SESSION_BYTES] __attribute__((aligned(32)));
    return begin_area(s,(uintptr_t)fallback,(uintptr_t)(fallback+sizeof fallback));
}
int basic_screen_save(void)
{
    unsigned i;volatile uint16_t *v;
    /* Menu callers do not nest. Reject reentry rather than overwrite a save. */
    if(!owner||!owner->active||screen_saved)return BASIC_BUSY;
    v=CW_GetVRAMAddress();
    for(i=0;i<SCREEN_BYTES/2u;i++)screen_backup[i]=v[24u*384u+i];
    screen_saved=1;basic_memory_report[11]=1;return 0;
}
void basic_screen_restore(void)
{
    unsigned i;volatile uint16_t *v;
    if(!screen_saved)return;
    v=CW_GetVRAMAddress();
    for(i=0;i<SCREEN_BYTES/2u;i++)v[24u*384u+i]=screen_backup[i];
    screen_saved=0;basic_memory_report[11]=0;
}
int basic_session_end(BasicSession *s)
{
    unsigned i;int rc=0;uint32_t *before,*after;
    if(!s||owner!=s||!s->active)return BASIC_BAD_INPUT;
    if(basic_runtime_active())return BASIC_BUSY;
    before=(uint32_t *)(void *)(s->graph-32);after=(uint32_t *)(void *)(s->graph+GRAPH_BYTES);
    for(i=0;i<sizeof graph_words/sizeof graph_words[0];i++)*(volatile uint32_t *)graph_words[i]=s->saved_graph_words[i];
    for(i=0;i<8;i++)if(s->guard_before[i]!=0x6badcafe||s->guard_after[i]!=0x6badcafe||before[i]!=0x6badcafe||after[i]!=0x6badcafe)rc=BASIC_WORKSPACE_CHANGED;
    before=(uint32_t *)(void *)screen_backup-8;after=(uint32_t *)(void *)(screen_backup+SCREEN_BYTES/2u);
    for(i=0;i<8;i++)if(before[i]!=0x6badcafe||after[i]!=0x6badcafe)rc=BASIC_WORKSPACE_CHANGED;
    if(screen_saved)rc=BASIC_WORKSPACE_CHANGED;
    if((uintptr_t)s->graph>=0x8c200000u&&*(volatile uint32_t *)(uintptr_t)0x8c0a04cc>(uintptr_t)before)rc=BASIC_WORKSPACE_CHANGED;
    if(basic_native_check&&basic_native_check())rc=BASIC_WORKSPACE_CHANGED;
    s->active=0;owner=0;screen_backup=0;screen_saved=0;return rc;
}
