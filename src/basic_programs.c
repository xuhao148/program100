#include "basic_programs.h"
#include "cw/program_api.h"

static const uint8_t system_dir[]="system";
typedef struct { uint8_t name[8]; uint32_t offset,length; uint8_t flags[4]; } MCSItem;
typedef struct { uint8_t name[8]; uint32_t items; uint16_t count,flags; } MCSDir;
typedef char MCSItem_size_check[(sizeof(MCSItem)==20)?1:-1];
typedef char MCSDir_size_check[(sizeof(MCSDir)==16)?1:-1];

static int name_size(const uint8_t *name)
{
    unsigned i;if(!name) return BASIC_PROGRAM_BAD_NAME;
    for(i=0;i<=8;i++) if(!name[i]) return i?(int)i:BASIC_PROGRAM_BAD_NAME;
    return BASIC_PROGRAM_BAD_NAME;
}
static int ready(void)
{
    if(!basic_os_supported()) return BASIC_WRONG_OS;
    return basic_runtime_active()?BASIC_BUSY:0;
}
static void copy_bytes(void *dst,const void *src,size_t n)
{
    uint8_t *d=dst;const uint8_t *s=src;size_t i;
    for(i=0;i<n;i++) d[i]=s[i];
}
/* Native MCS returns P1/P2 DRAM pointers on this firmware. Validate address
 * arithmetic before dereferencing metadata; do not invent a program-count cap. */
static int dram_range(uintptr_t p,size_t n)
{
    uintptr_t segment=p&0xe0000000u,physical=p&0x1fffffffu;
    if(segment!=0x80000000u&&segment!=0xa0000000u) return 0;
    return physical>=0x0c000000u&&physical<0x0c800000u&&n<=0x0c800000u-physical;
}
static int directory(MCSDir **dir)
{
    uint8_t index=0;int rc;
    *dir=0;
    rc=CW_MCS_FindDirectory(system_dir,dir,&index);
    if(rc==0x40) return BASIC_PROGRAM_NOT_FOUND;
    if(rc) return rc;
    if(!dram_range((uintptr_t)*dir,sizeof **dir)) return BASIC_PROGRAM_BAD_RECORD;
    if((*dir)->count&&!dram_range((*dir)->items,(size_t)(*dir)->count*sizeof(MCSItem)))
        return BASIC_PROGRAM_BAD_RECORD;
    return 0;
}
static int lookup(const uint8_t *name,MCSItem **item,uint8_t **data,uint32_t *length)
{
    uint8_t flags=0;int rc;
    *item=0;*data=0;*length=0;
    rc=CW_MCS_FindItem(system_dir,name,&flags,item,data,length);
    if(rc==0x30||rc==0x40) return BASIC_PROGRAM_NOT_FOUND;
    if(rc) return rc;
    if(flags!=0xc7) return BASIC_PROGRAM_WRONG_TYPE;
    if(!dram_range((uintptr_t)*item,sizeof **item)||*length<11||
       !dram_range((uintptr_t)*data,*length)) return BASIC_PROGRAM_BAD_RECORD;
    return 0;
}
static int describe(const MCSItem *item,const uint8_t *data,uint32_t length,BasicProgramInfo *info)
{
    unsigned i;
    if(!info) return 0;
    if(!dram_range((uintptr_t)item,sizeof *item)||length<11||
       !dram_range((uintptr_t)data,length)) return BASIC_PROGRAM_BAD_RECORD;
    for(i=0;i<8;i++) { info->name[i]=item->name[i]; }
    info->name[8]=0;
    copy_bytes(info->flags,item->flags,4);
    info->stored_bytes=length;info->payload_bytes=length-10;
    copy_bytes(info->header,data,10);
    return 0;
}
int basic_program_info(const uint8_t *name,BasicProgramInfo *info)
{
    MCSItem *item;uint8_t *data;uint32_t length;int rc;
    if(name_size(name)<0) return BASIC_PROGRAM_BAD_NAME;
    if((rc=ready())) return rc;
    rc=lookup(name,&item,&data,&length);
    return rc?rc:describe(item,data,length,info);
}
int basic_program_list(BasicProgramInfo *items,size_t capacity,size_t *count)
{
    MCSDir *dir;MCSItem *table;size_t i,n=0;int rc;
    if(!count||(!items&&capacity)) return BASIC_BAD_INPUT;
    *count=0;if((rc=ready())) return rc;
    rc=directory(&dir);if(rc==BASIC_PROGRAM_NOT_FOUND) return 0;if(rc) return rc;
    table=(MCSItem *)(uintptr_t)dir->items;
    for(i=0;i<dir->count;i++) if(table[i].flags[0]==0xc7) {
        uintptr_t base=(uintptr_t)table,offset=table[i].offset;
        if(base>UINT32_MAX-offset) return BASIC_PROGRAM_BAD_RECORD;
        if(table[i].length<11||!dram_range(base+offset,table[i].length)) return BASIC_PROGRAM_BAD_RECORD;
        if(n<capacity) {
            rc=describe(table+i,(const uint8_t *)(base+offset),table[i].length,items+n);
            if(rc) return rc;
        }
        n++;
    }
    *count=n;
    return n>capacity?BASIC_PROGRAM_BUFFER_SMALL:0;
}
int basic_program_read(const uint8_t *name,uint8_t header[10],uint8_t *payload,
                       size_t capacity,size_t *payload_bytes)
{
    MCSItem *item;uint8_t *data;uint32_t length;int rc;
    if(!payload_bytes||(!payload&&capacity)) return BASIC_BAD_INPUT;
    *payload_bytes=0;if(name_size(name)<0) return BASIC_PROGRAM_BAD_NAME;
    if((rc=ready())) return rc;
    if((rc=lookup(name,&item,&data,&length))) return rc;
    *payload_bytes=length-10;
    if(header) copy_bytes(header,data,10);
    if(capacity<*payload_bytes) return BASIC_PROGRAM_BUFFER_SMALL;
    copy_bytes(payload,data+10,*payload_bytes);
    return 0;
}
int basic_program_write(const uint8_t *name,const uint8_t header[10],
                        const uint8_t *payload,size_t payload_bytes,int replace)
{
    MCSItem *item;MCSDir *dir;uint8_t *old,*record;uint32_t old_length;
    size_t n,i;int rc,found;
    uint8_t kept_header[10]={0};
    if(name_size(name)<0) return BASIC_PROGRAM_BAD_NAME;
    if(!payload||!payload_bytes||payload_bytes>UINT32_MAX-13u)
        return BASIC_BAD_INPUT;
    if((rc=ready())) return rc;
    if(!basic_payload_terminated(payload,payload_bytes)) return BASIC_BAD_INPUT;
    rc=lookup(name,&item,&old,&old_length);
    if(rc&&rc!=BASIC_PROGRAM_NOT_FOUND) return rc;
    found=rc==0;
    if(found&&!replace) return BASIC_PROGRAM_EXISTS;
    if(header) copy_bytes(kept_header,header,10);
    else if(found) copy_bytes(kept_header,old,10);
    n=(payload_bytes+13u)&~(size_t)3;
    record=CW_sys_malloc(n);
    if(!record) return BASIC_PROGRAM_NO_MEMORY;
    copy_bytes(record,kept_header,10);copy_bytes(record+10,payload,payload_bytes);
    for(i=10+payload_bytes;i<n;i++) record[i]=0;
    rc=directory(&dir);
    if(rc==BASIC_PROGRAM_NOT_FOUND)
        rc=CW_MCS_CreateDirectory(system_dir);
    if(!rc) {
        if(!found) rc=CW_MCS_WriteItem(system_dir,name,0xc7,(uint32_t)n,record);
        else {
            /* WriteItem rejects existing C7 records. Use the same native
             * resize/copy primitives as its internal replacement path.
             * Grow first: insufficient MCS space leaves the old record intact.
             * These are synchronous MCS edits, not a power-loss transaction. */
            if(n>old_length)
                rc=CW_MCS_InsertItemBytes
                    (system_dir,name,0,(uint32_t)n-old_length,0);
            else if(n<old_length)
                rc=CW_MCS_DeleteItemBytes
                    (system_dir,name,0,old_length-(uint32_t)n);
            if(!rc)
                rc=CW_MCS_WriteItemBytes
                    (system_dir,name,0,(uint32_t)n,record);
        }
    }
    CW_sys_free(record);
    return rc;
}
int basic_program_delete(const uint8_t *name)
{
    MCSItem *item;uint8_t *data;uint32_t length;int rc;
    if(name_size(name)<0) return BASIC_PROGRAM_BAD_NAME;
    if((rc=ready())) return rc;
    if((rc=lookup(name,&item,&data,&length))) return rc;
    return CW_MCSDelVar2(system_dir,name);
}
int basic_program_rename(const uint8_t *name,const uint8_t *new_name)
{
    MCSItem *item;uint8_t *data;uint32_t length;int rc;unsigned i;
    if(name_size(name)<0||name_size(new_name)<0)return BASIC_PROGRAM_BAD_NAME;
    if((rc=ready()))return rc;
    if((rc=lookup(name,&item,&data,&length)))return rc;
    for(i=0;i<9&&name[i]==new_name[i];i++)if(!name[i])return 0;
    /* Use the native MCS rename operation to retain record metadata. */
    return CW_MCS_RenameItem(system_dir,name,new_name);
}
static void locate(uintptr_t cursor,BasicProgramLocation *location)
{
    MCSDir *dir;MCSItem *table;size_t i;int rc;
    location->available=0;location->name[0]=0;location->token_offset=UINT32_MAX;
    rc=directory(&dir);if(rc) return;
    table=(MCSItem *)(uintptr_t)dir->items;
    for(i=0;i<dir->count;i++) if(table[i].flags[0]==0xc7) {
        uintptr_t base=(uintptr_t)table,offset=table[i].offset,data;
        if(base>UINT32_MAX-offset||table[i].length<11) continue;
        data=base+offset;
        if(!dram_range(data,table[i].length)) continue;
        if(cursor>=data+10&&cursor<data+table[i].length) {
            copy_bytes(location->name,table[i].name,8);location->name[8]=0;
            location->token_offset=(uint32_t)(cursor-data-10);location->available=1;return;
        }
    }
}
int basic_run_named(BasicRuntime *runtime,const uint8_t *name,
                    BasicRunResult *result,BasicProgramLocation *location)
{
    uint8_t invocation[12];int n=name_size(name),rc;unsigned i;
    if(location){location->available=0;location->name[0]=0;location->token_offset=UINT32_MAX;}
    if(n<0) return BASIC_PROGRAM_BAD_NAME;
    invocation[0]=0xed;invocation[1]='"';
    for(i=0;i<(unsigned)n;i++) invocation[2+i]=name[i];
    invocation[2+n]='"';invocation[3+n]=0;
    rc=basic_run_invocation(runtime,invocation,(size_t)n+4,result);
    if(!rc&&location&&result->native_return==0)
        locate(runtime->last_native_cursor,location);
    return rc;
}
