#include "basic_catalog.h"
#include "basic_programs.h"
#include "cw/program_api.h"
typedef struct {uint16_t cp;char text[86];} Line;
typedef struct {uint16_t cp,reserved;const char *text;} Ref;
typedef struct Item {uintptr_t label;uint32_t flags,value;struct Item *children;void *callback;} Item;
typedef struct {const Line *title,*body;Item *items;uint8_t title_rows,body_rows,visible_rows,selection;uint32_t flags;int key;} Menu;
typedef char native_size[(sizeof(Item)==20&&sizeof(Menu)==24)?1:-1];
/* The installed OS owns token spellings; semantic grouping metadata is embedded. */
#define CATALOG_LIMIT 1024u
#define CATALOG_GROUPS 26u
#include "catalog_groups.h"
#include "catalog_alphabet.h"
typedef struct {uint16_t token;uint8_t group;char text[86];Ref label;} CatalogCommand;
/* Explicit settings actions, independent of the catalog's inventory/order. */
static const uint16_t setting_codes[]={0xda,0xdb,0xdc,0xf7c3,0xf7d3,0xf77d,0xf77a,0xf77c,0xf7c2,0xf7d2,0xf99a,0xf7c4,0xf7d4,0xe3,0xe4,0xd9,0xf90b,0xf90c,0xdd,0xf71c,0xf71d,0xf71e,0xf71f,0xf9f4,0xf770,0xf771,0xf7c5,0xf7d5,0xf778,0xf779,0xf7c0,0xf7d0,0xf7c1,0xf7d1,0xf760,0xf761,0xf91c,0xf7c6,0xf7d6,0xf788,0xf91d,0xf7c7,0xf7d7,0xf776,0xf777,0xf908,0xf909,0xf90a,0xf7ce,0xf7cd,0xf7be,0xf7bf,0xf9b9,0xf9ba,0xf9b6,0xf9b5,0xf9bb,0xf9bc,0xf919,0xf92b,0xf730,0xf731,0xf787,0xf789,0xf999,0xf99b,0x7f35,0x7f34,0xf99d,0x7f36,0xf99e,0xf99f};
static unsigned category(uint16_t code)
{
    unsigned group,i;
    for(group=0;group<CATALOG_GROUPS-1;group++)for(i=0;i<command_groups[group].count;i++)
        if(command_groups[group].codes[i]==code)return group+1;
    return 0;
}
static int spelling_order(const char *a,const char *b)
{
    unsigned char x,y;
    while(*a==' '||*a=='['||*a=='>')a++;
    while(*b==' '||*b=='['||*b=='>')b++;
    do {
        x=(unsigned char)*a++;y=(unsigned char)*b++;
        if(x==']'&&!*a)x=0;
        if(y==']'&&!*b)y=0;
        if(x>='a'&&x<='z')x-=32;
        if(y>='a'&&y<='z')y-=32;
        if(x!=y)return x<y?-1:1;
    } while(x);
    return 0;
}
static int busy;
static void token_text(uint16_t code,char text[86])
{
    char full[128];unsigned i=0;
    /* The dictionary search key is metadata, never a display label. Match
     * Program's own native token spelling for symbols and commands alike. */
    CW_OpCodeToStr(code,full);
    while(i<85&&full[i]){text[i]=full[i];i++;}text[i]=0;
}
void basic_token_spelling(uint16_t code,char text[86]) {token_text(code,text);}
static void catalog_text(uint16_t code,char text[86])
{token_text(code,text);}
static int popup(const char *title,Item *items,unsigned visible)
{
    Line line;unsigned i;line.cp=0;
    for(i=0;i<85&&title[i];i++){line.text[i]=title[i];}
    line.text[i]=0;
    {
        const Menu menu={&line,0,items,1,0,(uint8_t)visible,0,0x102,0};
        return CW_RunPopupMenu(&menu);
    }
}
/* Persistent records contain no RAM pointers or native menu structures. */
static CatalogCommand *cached_commands;
static unsigned cached_count;
static const uint16_t cache_path[]={'\\','\\','f','l','s','0','\\','P','R','G','M','C','A','T','.','d','a','t',0};
#define CACHE_MAGIC 0x50474331u
#define CACHE_SCHEMA 3u
/* state: 1=storage file, 2=generated; count, packed bytes, write status. */
uint32_t basic_catalog_report[4];
static uint32_t source_key(void)
{
    unsigned i,j;uint32_t key=2166136261u;
    const volatile uint8_t *version=(const volatile uint8_t *)(uintptr_t)0x80020020;
    for(i=0;i<10;i++)key=(key^version[i])*16777619u;
    /* Cache invalidation for a changed dictionary, not a whole-ROM gate. */
    for(i=0;i<CATALOG_LIMIT;i++){
        const volatile uint8_t *r=(const volatile uint8_t *)(uintptr_t)(0x80398ec8u+i*36u);
        if(r[0]==255&&r[1]==255)break;
        for(j=0;j<36;j++)key=(key^r[j])*16777619u;
    }
    return key;
}
static int cache_read(CatalogCommand *data,unsigned *count,uint32_t key)
{
    uint8_t *raw;int h,size,read,closed,valid=0;unsigned n,i,j,at=20;const uint32_t *head;
    h=CW_Bfile_OpenFile_OS(cache_path,0,0);
    if(h<0)return 0;
    size=CW_Bfile_GetFileSize_OS(h);
    if(size<20||size>20+(int)CATALOG_LIMIT*89){CW_Bfile_CloseFile_OS(h);return 0;}
    raw=CW_sys_malloc((size_t)size);
    if(!raw){CW_Bfile_CloseFile_OS(h);return 0;}
    read=CW_Bfile_ReadFile_OS(h,raw,size,0);
    closed=CW_Bfile_CloseFile_OS(h);
    if(read!=size||closed<0)goto done;
    head=(const uint32_t *)(const void *)raw;
    if(head[0]!=CACHE_MAGIC||head[1]!=CACHE_SCHEMA||head[2]!=key||head[4]!=(uint32_t)size)goto done;
    n=head[3];if(!n||n>CATALOG_LIMIT)goto done;
    for(i=0;i<n;i++){
        unsigned length;
        if(size-at<4)goto done;
        data[i].token=(uint16_t)((raw[at]<<8)|raw[at+1]);data[i].group=raw[at+2];length=raw[at+3];at+=4;
        if(!data[i].token||!data[i].group||data[i].group>=CATALOG_GROUPS||!length||length>85||length>(unsigned)size-at)goto done;
        for(j=0;j<length;j++){if(!raw[at+j])goto done;data[i].text[j]=(char)raw[at+j];}
        data[i].text[length]=0;at+=length;
    }
    if(at!=(unsigned)size)goto done;
    *count=n;basic_catalog_report[2]=(uint32_t)size;valid=1;
done:
    CW_sys_free(raw);return valid;
}
static int cache_write(const CatalogCommand *data,unsigned n,uint32_t key)
{
    unsigned i,j,bytes=20,at=20;uint8_t *raw;uint32_t magic=0,length;int rc,h,written,closed;
    for(i=0;i<n;i++){for(j=0;data[i].text[j];j++){}bytes+=4+j;}
    raw=CW_sys_malloc(bytes);if(!raw)return BASIC_PROGRAM_NO_MEMORY;
    ((uint32_t *)(void *)raw)[0]=CACHE_MAGIC;((uint32_t *)(void *)raw)[1]=CACHE_SCHEMA;
    ((uint32_t *)(void *)raw)[2]=key;((uint32_t *)(void *)raw)[3]=n;((uint32_t *)(void *)raw)[4]=bytes;
    for(i=0;i<n;i++){
        for(j=0;data[i].text[j];j++){}
        raw[at++]=(uint8_t)(data[i].token>>8);raw[at++]=(uint8_t)data[i].token;
        raw[at++]=data[i].group;raw[at++]=(uint8_t)j;
        for(j=0;data[i].text[j];j++)raw[at++]=(uint8_t)data[i].text[j];
    }
    h=CW_Bfile_OpenFile_OS(cache_path,0,0);
    rc=0;
    if(h>=0){
        written=CW_Bfile_ReadFile_OS(h,&magic,4,0);
        closed=CW_Bfile_CloseFile_OS(h);
        /* Refuse an unrelated file occupying the reserved cache name. */
        if(written!=4||magic!=CACHE_MAGIC)rc=BASIC_PROGRAM_EXISTS;
        else if(closed<0)rc=closed;
        else rc=CW_Bfile_DeleteEntry(cache_path);
    }
    if(!rc){
        length=bytes;rc=CW_Bfile_CreateEntry_OS(cache_path,1,&length);
        if(!rc){
            h=CW_Bfile_OpenFile_OS(cache_path,2,0);
            if(h<0)rc=h;
            else{
                written=CW_Bfile_WriteFile_OS(h,raw,(int)bytes);
                closed=CW_Bfile_CloseFile_OS(h);
                rc=written==(int)bytes?(closed<0?closed:0):written<0?written:BASIC_PROGRAM_BAD_RECORD;
            }
            if(rc)CW_Bfile_DeleteEntry(cache_path);
        }
    }
    basic_catalog_report[2]=bytes;CW_sys_free(raw);return rc;
}
static void catalog_progress(unsigned current)
{
    static unsigned last;
    if(current&&current<100&&current/5==last/5)return;
    last=current;
    CW_ProgressBar2((const unsigned char *)"Building catalog",(int)current,100);
    /* Native progress already transfers its updated scanlines. */
}
void basic_catalog_release(void)
{
    if(cached_commands)CW_sys_free(cached_commands);
    cached_commands=0;cached_count=0;
}
int basic_catalog_prepare(void)
{
    CatalogCommand *data;unsigned i,j,n=0;uint32_t key;int rc=0;
    if(cached_commands)return 0;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    if(basic_runtime_active())return BASIC_BUSY;
    data=CW_sys_malloc(CATALOG_LIMIT*sizeof *data);
    if(!data)return BASIC_PROGRAM_NO_MEMORY;
    key=source_key();
    if(cache_read(data,&n,key)){basic_catalog_report[0]=1;goto ready;}
    catalog_progress(0);
    for(i=0;i<CATALOG_LIMIT;i++){
        const volatile uint16_t *record=(const volatile uint16_t *)(uintptr_t)(0x80398ec8u+i*36u);
        uint16_t token=record[0];if(token==0xffff)break;if(!token)continue;
        for(j=0;j<n&&data[j].token!=token;j++){}if(j<n)continue;
        data[n++].token=token;
    }
    if(i==CATALOG_LIMIT||n>CATALOG_LIMIT-2){rc=BASIC_BAD_INPUT;goto fail;}
    for(i=0;i<2;i++){uint16_t token=0xf705u+i;for(j=0;j<n&&data[j].token!=token;j++){}if(j==n)data[n++].token=token;}
    for(i=0;i<n;i++){
        token_text(data[i].token,data[i].text);data[i].group=category(data[i].token);
        if(!(i&15))catalog_progress(5+i*65/n);
    }
    for(i=1;i<n;i++){
        CatalogCommand x=data[i];j=i;while(j&&spelling_order(x.text,data[j-1].text)<0){data[j]=data[j-1];j--;}data[j]=x;
        if(!(i&31))catalog_progress(70+i*25/n);
    }
    catalog_progress(95);rc=cache_write(data,n,key);
    basic_catalog_report[0]=2;basic_catalog_report[3]=(uint32_t)rc;
    catalog_progress(100);
ready:
    cached_commands=data;cached_count=n;basic_catalog_report[1]=n;
    return rc; /* A cache-write error leaves the in-memory catalog usable. */
fail:
    CW_sys_free(data);return rc;
}
static unsigned alphabet_bucket(uint16_t token)
{
    unsigned lo=0,hi=sizeof alphabet_tokens/sizeof *alphabet_tokens;
    while(lo<hi){unsigned mid=lo+(hi-lo)/2;if(alphabet_tokens[mid].token<token)lo=mid+1;else hi=mid;}
    return lo<sizeof alphabet_tokens/sizeof *alphabet_tokens&&alphabet_tokens[lo].token==token?alphabet_tokens[lo].bucket:26;
}
static const char *const alphabet_labels[]={"A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R","S","T","U","V","W","X","Y","Z","Symbols"};
static Ref alphabet_refs[27];
int basic_catalog_select(void)
{
    CatalogCommand *data;Item *leaves=0,root[CATALOG_GROUPS+1];Ref refs[CATALOG_GROUPS];
    unsigned letters[27]={0},letter_offset[27],letter_used[27]={0},i,j,n,at=28,count[CATALOG_GROUPS]={0},offset[CATALOG_GROUPS],used[CATALOG_GROUPS]={0};int chosen,result=BASIC_BAD_INPUT,saved;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    if(busy||basic_runtime_active())return BASIC_BUSY;
    if(!cached_commands){result=basic_catalog_prepare();if(!cached_commands)return result;}
    data=cached_commands;n=cached_count;
    busy=1;saved=CW_Bkey_GetAllFlags();
    for(i=0;i<n;i++){data[i].label=(Ref){0,0,data[i].text};count[0]++;letters[alphabet_bucket(data[i].token)]++;
        count[data[i].group]++;}
    for(i=1;i<CATALOG_GROUPS;i++){offset[i]=at;at+=count[i]+1;}
    for(i=0;i<27;i++){letter_offset[i]=at;at+=letters[i]+1;}
    leaves=CW_sys_malloc(at*sizeof *leaves);
    if(!leaves){result=BASIC_PROGRAM_NO_MEMORY;goto done;}
    for(i=0;i<at;i++)leaves[i]=(Item){0,0,0,0,0};
    for(i=0;i<n;i++){
        Item item={(uintptr_t)&data[i].label,4,0x10000u+data[i].token,0,0};
        j=alphabet_bucket(data[i].token);leaves[letter_offset[j]+letter_used[j]++]=item;
    }
    j=0;for(i=0;i<27;i++)if(letters[i]){
        alphabet_refs[j]=(Ref){0,0,alphabet_labels[i]};
        leaves[j]=(Item){(uintptr_t)&alphabet_refs[j],0x1001,201+i,leaves+letter_offset[i],0};j++;
    }
    offset[0]=0;
    /* Fixed semantic group order, independent of the All spelling order. */
    for(j=1;j<CATALOG_GROUPS;j++){
        unsigned k,p;
        for(k=0;k<command_groups[j-1].count;k++)for(p=0;p<n;p++)
            if(data[p].token==command_groups[j-1].codes[k]){
                leaves[offset[j]+used[j]++]=(Item){(uintptr_t)&data[p].label,4,0x10000u+data[p].token,0,0};break;
            }
    }
    j=0;for(i=0;i<CATALOG_GROUPS;i++)if(count[i]){refs[j]=(Ref){0,0,catalog_titles[i]};root[j]=(Item){(uintptr_t)&refs[j],0x1001,101+i,leaves+offset[i],0};j++;}
    root[j]=(Item){0,0,0,0,0};chosen=popup("Catalog",root,5);
    result=chosen==30003?BASIC_UI_HOME:chosen>=0x10000&&chosen<0x20000?chosen-0x10000:-1;
done:
    if(leaves)CW_sys_free(leaves);
    if(!basic_catalog_report[3])basic_catalog_release();
    CW_Bkey_SetAllFlags(saved);busy=0;return result;
}
int basic_frontend_tools_menu(void)
{
    static const Ref labels[]={{0,0,"Characters"},{0,0,"Run"},{0,0,"Run settings"}};
    Item items[4];unsigned i;
    for(i=0;i<3;i++)items[i]=(Item){(uintptr_t)(labels+i),4,101+i,0,0};
    items[3]=(Item){0,0,0,0,0};return popup("Tools",items,3);
}
int basic_base_select(void)
{
    static const char *const titles[]={"Number base","Logic","Display"};
    static const uint16_t codes[]={0x94,0x84,0xb4,0xa4,0xba,0xaa,0xa7,0x9a,0x8a,0xb7,0xf901,0xf902,0xf903,0xf904};
    static const unsigned counts[]={4,6,4};
    Item root[4],leaves[17];Ref root_refs[3],refs[14];char text[14][86];unsigned i,j,at=0,pos=0;int chosen,saved;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    if(busy||basic_runtime_active())return BASIC_BUSY;
    busy=1;saved=CW_Bkey_GetAllFlags();
    for(i=0;i<3;i++){
        root_refs[i]=(Ref){0,0,titles[i]};root[i]=(Item){(uintptr_t)(root_refs+i),1,101+i,leaves+pos,0};
        for(j=0;j<counts[i];j++){
            token_text(codes[at],text[at]);refs[at]=(Ref){0,0,text[at]};
            leaves[pos++]=(Item){(uintptr_t)(refs+at),4,0x10000u+codes[at],0,0};at++;
        }
        leaves[pos++]=(Item){0,0,0,0,0};
    }
    root[3]=(Item){0,0,0,0,0};chosen=popup("Base-N",root,3);
    CW_Bkey_SetAllFlags(saved);busy=0;
    return chosen==30003?BASIC_UI_HOME:chosen>=0x10000&&chosen<0x20000?chosen-0x10000:-1;
}
int basic_mode_select(void)
{
    static const char *const titles[]={"Angle","Coordinates","Grid","Axes","Label","Display","Sketch line","Draw","Derivative","Background","Functions","Simultaneous","Stat window","List file","Locus","Table variable","Sigma display","Residual","Complex","Fraction","Draw speed","Date","Payment","Periods","Inequality","Simplification","Quartiles","Plot/line color"};
    static const uint8_t counts[]={3,2,3,3,2,6,5,2,2,2,2,2,2,1,2,2,2,2,3,2,2,2,2,2,2,2,2,8};
    static Item root[29],leaves[100];static Ref root_refs[28],leaf_refs[72];static char text[72][86];
    const uint16_t *codes=setting_codes;unsigned i,j,at=0,pos=0;int chosen,saved;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    if(busy||basic_runtime_active())return BASIC_BUSY;
    busy=1;saved=CW_Bkey_GetAllFlags();
    for(i=0;i<28;i++) {
        root_refs[i]=(Ref){0,0,titles[i]};root[i]=(Item){(uintptr_t)(root_refs+i),1,101+i,leaves+pos,0};
        for(j=0;j<counts[i];j++) {
            catalog_text(codes[at],text[at]);leaf_refs[at]=(Ref){0,0,text[at]};
            leaves[pos++]=(Item){(uintptr_t)(leaf_refs+at),4,0x10000u+codes[at],0,0};at++;
        }
        leaves[pos++]=(Item){0,0,0,0,0};
    }
    root[28]=(Item){0,0,0,0,0};chosen=popup("Settings",root,5);
    CW_Bkey_SetAllFlags(saved);busy=0;
    return chosen==30003?BASIC_UI_HOME:chosen>=0x10000&&chosen<0x20000?chosen-0x10000:-1;
}
int basic_angle_unit(void)
{return basic_os_supported()?CW_GetSetupSetting(0x13):BASIC_WRONG_OS;}
int basic_settings_menu(BasicRuntime *rt,BasicRunResult *out)
{
    static const Ref angle={0,0,"Angle"},units[]={{0,0,"Deg"},{0,0,"Rad"},{0,0,"Gra"}};
    Item choices[4],root[2];unsigned i;int selected,current,saved,rc=0;uint8_t token[2];
    if(!basic_os_supported())return BASIC_WRONG_OS;
    if(!rt||!out)return BASIC_BAD_INPUT;
    if(busy||basic_runtime_active())return BASIC_BUSY;
    busy=1;saved=CW_Bkey_GetAllFlags();current=basic_angle_unit();
    for(i=0;i<3;i++)choices[i]=(Item){(uintptr_t)(units+i),0x24u+((int)i==current?0x10000u:0),201+i,0,0};
    choices[3]=(Item){0,0,0,0,0};
    root[0]=(Item){(uintptr_t)&angle,1,101,choices,0};root[1]=(Item){0,0,0,0,0};
    selected=popup("Settings",root,3);
    CW_Bkey_SetAllFlags(saved);busy=0;
    if(selected<201||selected>203)return 0;
    token[0]=(uint8_t)(0xda+selected-201);token[1]=0;
    rc=basic_run(rt,token,2,out);
    if(rc)return rc;
    if(out->native_return!=1||basic_angle_unit()!=selected-201)return BASIC_BAD_INPUT;
    return 1;
}
static int boundary(const BasicTokenBuffer *b,size_t cursor)
{
    size_t p=0;
    while(p<cursor){uint8_t c=b->data[p++];if(CW_IsLeadByte(c)){if(p>=b->length)return 0;p++;}}
    return p==cursor;
}
int basic_token_insert(BasicTokenBuffer *b,uint16_t code)
{
    size_t n=code>255?2:1,i;
    if(!b||!b->data||!code||b->length>=b->capacity||b->cursor>b->length)return BASIC_BAD_INPUT;
    if(n>b->capacity-1-b->length)return -24;
    if(!boundary(b,b->cursor))return BASIC_BAD_INPUT;
    for(i=b->length+1;i>b->cursor;i--)b->data[i+n-1]=b->data[i-1];
    if(n==2)b->data[b->cursor++]=(uint8_t)(code>>8);
    b->data[b->cursor++]=(uint8_t)code;b->length+=n;return 0;
}
int basic_token_backspace(BasicTokenBuffer *b)
{
    size_t p=0,previous=0,n,i;
    if(!b||!b->data||b->cursor>b->length)return BASIC_BAD_INPUT;
    if(!b->cursor)return 0;
    if(!boundary(b,b->cursor))return BASIC_BAD_INPUT;
    while(p<b->cursor){previous=p;{uint8_t c=b->data[p++];if(CW_IsLeadByte(c))p++;}}
    n=b->cursor-previous;
    for(i=b->cursor;i<=b->length;i++)b->data[i-n]=b->data[i];
    b->length-=n;b->cursor=previous;return 0;
}
void basic_frontend_home(const BasicTokenBuffer *b)
{
    volatile uint16_t *v=CW_GetVRAMAddress();size_t i,p=0;char text[86];int x=2,y=32;
    typedef int(*Print)(int,int,const char *,int,int,int,int,int,int);
    Print print=CW_PrintCXY;
    for(i=24*384;i<216*384;i++)v[i]=0xffff;
    print(2,2,"Program",0,-1,0,0xffff,1,0);
    while(p<b->length&&y<140){uint16_t code=b->data[p++];
        if(CW_IsLeadByte(code)&&p<b->length)code=(uint16_t)((code<<8)|b->data[p++]);
        if(code==13){x=2;y+=26;continue;}
        if(code<128){text[0]=(char)code;text[1]=0;}else token_text(code,text);
        x=print(x,y,text,0,-1,0,0xffff,1,0);if(x>330){x=2;y+=26;}
    }
    i=(size_t)basic_angle_unit();print(2,166,i<3?(const char *[]) {"Deg","Rad","Gra"}[i]:"",0,-1,0,0xffff,1,0);
    CW_Bdisp_PutDisp_DD();
}
