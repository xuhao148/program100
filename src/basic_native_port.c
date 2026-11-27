#include "basic_runtime.h"
#include "cw/program_api.h"
/* Copy the supported OS 2.00 fragments into the loader-provided arena.
 * The source tree contains relocation metadata rather than firmware payloads. */
int basic_matrix_enter(int,int *);
int basic_vector_enter(int,int *);
int basic_graph_getkey(int *);
int basic_list_getkey(int *);
int basic_table_getkey(int *);
int basic_stats_getkey(int *);
int basic_stats_enter(int,int *);
int basic_dynamic_enter(int,void *,int *);
void basic_dynamic_error(int);
int basic_capture_render(int);
int basic_list_enter(int,int,int *);
int basic_command_menu(int,const char *const *);
#include "native_loader_data.h"
static uintptr_t native_base;
/* Runtime allocation diagnostics: base, size, end, state and relocation counts. */
uint32_t basic_native_report[10];
static int native_compatibility;
static uint32_t native_crc(const volatile uint8_t *p,unsigned size)
{
    uint32_t crc=0xffffffffu;unsigned i,j;
    for(i=0;i<size;i++){crc^=p[i];for(j=0;j<8;j++)crc=(crc>>1)^(0xedb88320u&(0u-(crc&1u)));}
    return ~crc;
}
int basic_native_compatible(void)
{
    unsigned i;
    if(native_compatibility)return native_compatibility>0;
    native_compatibility=-1;
    for(i=0;i<sizeof native_regions/sizeof native_regions[0];i++){
        const struct NativeRegion *r=&native_regions[i];
        uint32_t actual=native_crc((const volatile uint8_t *)(uintptr_t)r->source,r->size);
        if(actual!=r->crc){basic_native_report[3]=2;basic_native_report[6]=r->source;basic_native_report[7]=r->crc;basic_native_report[8]=actual;return 0;}
    }
    native_compatibility=1;return 1;
}
int basic_native_check(void)
{
    unsigned i;if(!native_base)return BASIC_BAD_INPUT;
    for(i=0;i<8;i++)if(((volatile uint32_t *)(native_base-32))[i]!=0x6badcafeu||((volatile uint32_t *)(native_base+BASIC_PORT_BYTES))[i]!=0x6badcafeu)return BASIC_WORKSPACE_CHANGED;
    return 0;
}
int basic_native_prepare(uintptr_t start,uintptr_t end)
{
    uintptr_t base=(start+31u)&~(uintptr_t)31u;unsigned i,j;
    basic_native_report[3]=1;native_base=0;
    if(base<start||end<base||end-base<BASIC_PORT_BYTES+64u)return BASIC_BAD_INPUT;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    /* basic_os_supported validates only this profile's code/data fragments. */
    base+=32;
    for(i=0;i<BASIC_PORT_BYTES/4;i++)((volatile uint32_t *)base)[i]=0;
    for(i=0;i<8;i++){((volatile uint32_t *)(base-32))[i]=0x6badcafeu;((volatile uint32_t *)(base+BASIC_PORT_BYTES))[i]=0x6badcafeu;}
    for(i=0;i<sizeof native_regions/sizeof native_regions[0];i++){
        const struct NativeRegion *r=&native_regions[i];
        const volatile uint8_t *src=(const volatile uint8_t *)(uintptr_t)r->source;
        volatile uint8_t *dst=(volatile uint8_t *)(base+r->offset);
        for(j=0;j<r->size;j++)dst[j]=src[j];
    }
    for(i=0;i<sizeof native_patches/sizeof native_patches[0];i++){
        const struct NativePatch *p=&native_patches[i];
        uintptr_t target=(p->target&0x80000000u)?native_hooks[p->target&0x7fffffffu]:base+p->target;
        *(volatile uint32_t *)(base+p->offset)=(uint32_t)target;
    }
    /* Same SH4 cache ordering used by the MPM self-relocator. */
    for(i=0;i<BASIC_PORT_BYTES;i+=32){uintptr_t line=base+i;__asm__ volatile("ocbwb @%0\n\tsynco\n\ticbi @%0"::"r"(line):"memory");}
    native_base=base;
    CW_BindRuntimeFunctions(base);
    basic_native_report[0]=(uint32_t)base;basic_native_report[1]=BASIC_PORT_BYTES;
    basic_native_report[2]=(uint32_t)(base+BASIC_PORT_BYTES+32);basic_native_report[3]=0;
    basic_native_report[4]=sizeof native_regions/sizeof native_regions[0];basic_native_report[5]=sizeof native_patches/sizeof native_patches[0];
    basic_native_report[9]=BASIC_PORT_COPIED_BYTES;
    return 0;
}
uintptr_t basic_execution_entry(void){return native_base?(uintptr_t)CW_Runtime_BasicExecute:0;}
extern int basic_result_key(void);
extern int basic_result_menu(const char *,const char *const *,unsigned);
uint32_t basic_result_grid[7];
uint32_t basic_result_guard_ok;
char basic_result_cell[86];
/* The grid renderer and navigator consume these seven words.
 * Cell values, display text and format state have separate lifetimes. */
typedef struct {
    int name,top,left,row,col,rows,cols;
} MatrixGrid;
typedef char MatrixGridSize[(sizeof(MatrixGrid)==28)?1:-1];
typedef struct {
    uint32_t before;MatrixGrid grid;uint32_t grid_end;
    uint32_t value[6],value_end;
    char text[100];uint32_t text_end;
    uint8_t format[4];uint32_t after;
    int valid;
} MatrixView;
static int matrix_guard(const MatrixView *v)
{
    return v->before==0x6badcafe&&v->grid_end==0x6badcafe&&
        v->value_end==0x6badcafe&&v->text_end==0x6badcafe&&v->after==0x6badcafe&&
        v->format[1]==0xa5&&v->format[2]==0xa5&&v->format[3]==0xa5;
}
static void matrix_select_cell(MatrixView *v,int type)
{
    MatrixGrid *g=&v->grid;
    v->format[0]=0;
    v->valid=!(type==1?CW_Matrix_GetElement:CW_Vector_GetElement)
        (g->name,g->row,g->col,v->value);
    if(v->valid)CW_FormatValueForGrid(v->value,v->text,v->format);
    else {v->text[0]='?';v->text[1]=0;}
}
static void matrix_draw(MatrixView *v,int type)
{
    volatile uint16_t *pixels=CW_GetVRAMAddress();unsigned i;
    for(i=24u*384;i<216u*384;i++)pixels[i]=0xffff;
    CW_MatrixGrid_Draw(type,&v->grid,v->text);
    basic_result_grid[0]=(uint32_t)type;
    basic_result_grid[1]=(uint32_t)v->grid.row;basic_result_grid[2]=(uint32_t)v->grid.col;
    basic_result_grid[3]=(uint32_t)v->grid.top;basic_result_grid[4]=(uint32_t)v->grid.left;
    basic_result_grid[5]=(uint32_t)v->grid.rows;basic_result_grid[6]=(uint32_t)v->grid.cols;
    for(i=0;i<85;i++){basic_result_cell[i]=v->text[i];}
    basic_result_cell[85]=0;
    /* The native grid still draws a legacy function-key strip. Its operations
     * are exposed by the TOOLS popup, so leave this strip empty. */
    for(i=192u*384;i<216u*384;i++)pixels[i]=0xffff;
    CW_Bdisp_PutDisp_DD();
}
static int matrix_view(int type,int name,int *out)
{
    MatrixView view={0};MatrixGrid *g=&view.grid;
    int key,chosen,rc;
    static const char *const tools[]={"Fraction / decimal","Fraction conversion","Engineering left","Engineering right"};
    view.before=view.grid_end=view.value_end=view.text_end=view.after=0x6badcafe;
    view.format[1]=view.format[2]=view.format[3]=0xa5;
    basic_result_guard_ok=1;*out=30002;
    g->name=(uint8_t)name;g->top=g->left=g->row=g->col=1;
    rc=(type==1?CW_Matrix_GetDimensions:CW_Vector_GetDimensions)(name,&g->rows,&g->cols);
    if(!matrix_guard(&view)){basic_result_guard_ok=0;return 77;}
    if(rc||g->rows<1||g->cols<1)return 77;
    CW_Basic_SetGridViewActive(1);
    matrix_select_cell(&view,type);
    for(;;){
        matrix_draw(&view,type);
        if(!matrix_guard(&view)){basic_result_guard_ok=0;break;}
        key=basic_result_key();
        if(key==30002||key==30004||key==30015){*out=key;break;}
        chosen=key==30046?101:key==30026?102:key==31051?103:key==31052?104:0;
        if(key==30068)chosen=basic_result_menu("Tools",tools,4);
        /* Both raw format actions and TOOLS act on the current display;
         * cancelling a popup keeps that display intact. */
        if(chosen>=101&&chosen<=104){
            if(!view.valid)continue;
            switch(chosen){
            case 101:CW_ToggleResultFractionDecimal(view.value,view.text,view.format,0);break;
            case 102:CW_ConvertResultFraction(view.value,view.text,view.format,0);break;
            case 103:case 104:CW_ShiftResultEngineering(view.value,view.text,chosen==104,view.format);break;
            default:break;
            }
        }else if(key==30018||key==30023||key==30020||key==30021||key==30065||key==30066){
            CW_MatrixGrid_HandleKey(g,key,view.text);
            /* Navigation requests a newly selected cell's default display;
             * redraws and format actions never reload or reformat it. */
            matrix_select_cell(&view,type);
        }
        if(!matrix_guard(&view)){basic_result_guard_ok=0;break;}
    }
    CW_Basic_SetGridViewActive(0);basic_result_grid[0]=0;
    return basic_result_guard_ok?0:77;
}
static int matrix_result(int type,int name,int *key)
{
    int flags=CW_Bkey_GetAllFlags(),format=CW_GetSetupSetting(0x3d),rc;
    CW_Bkey_SetAllFlags(0xe6);rc=matrix_view(type,name,key);
    CW_SetSetupSetting(0x3d,format);CW_Bkey_SetAllFlags(flags);return rc;
}
int basic_matrix_enter(int name,int *key){return matrix_result(1,name,key);}
int basic_vector_enter(int name,int *key){return matrix_result(2,name,key);}
int basic_list_enter(int name,int mode,int *key)
{
    int format=CW_GetSetupSetting(0x3d),rc;
    basic_result_grid[0]=4;
    rc=CW_Runtime_ListResultView(name,mode,key);
    CW_SetSetupSetting(0x3d,format);basic_result_grid[0]=0;return rc;
}
static int graph_tools(void)
{
    static const char *const root[]={"Trace","Zoom","View Window","Sketch","G-Solve","Graph / Text"};
    static const char *const zoom[]={"Box","Factor","In","Out","Auto","Original","Square","Round","Integer","Previous"};
    static const char *const sketch[]={"Clear","Tangent","Normal","Inverse","Plot","Line","Circle","Vertical","Horizontal"};
    static const char *const plot[]={"Plot","Plot On","Plot Off","Plot Change"};
    static const char *const line[]={"Line","F-Line"};
    static const char *const solve[]={"Root","Maximum","Minimum","Y-intercept","Intersection","Y calculation","X calculation","Integral"};
    static const char *const integral[]={"Integral","Integral (roots)","Integral (intersection)","Integral (mixed)"};
    static const int plot_keys[]={30224,30231,30232,30233};
    static const int integral_keys[]={30247,30262,30263,30264};
    int selected=basic_result_menu("Tools",root,6),item;
    if(selected==101)return 30210;
    if(selected==103)return 30030;
    if(selected==106)return 30039;
    if(selected==102){item=basic_result_menu("Zoom",zoom,10);return item>=101&&item<=110?30200+item-101:0;}
    if(selected==104){item=basic_result_menu("Sketch",sketch,9);
        if(item>=101&&item<=104)return 30220+item-101;
        if(item>=107&&item<=109)return 30226+item-107;
        if(item==105){item=basic_result_menu("Plot",plot,4);return item>=101&&item<=104?plot_keys[item-101]:0;}
        if(item==106){item=basic_result_menu("Line",line,2);return item>=101&&item<=102?(item==101?30225:30234):0;}
    }
    if(selected==105){item=basic_result_menu("G-Solve",solve,8);
        if(item>=101&&item<=107)return 30240+item-101;
        if(item==108){item=basic_result_menu("Integral",integral,4);return item>=101&&item<=104?integral_keys[item-101]:0;}
    }
    return 0;
}
int basic_graph_getkey(int *out)
{
    int status,key,chosen;unsigned i;uint16_t *saved;
    volatile uint16_t *v=CW_GetVRAMAddress();
    for(;;){
        status=CW_GetKey(&key);if(status)return status;
        if(key!=30068){*out=key;return 0;}
        saved=CW_sys_malloc(384u*192u*2u);
        if(!saved)return 1;
        for(i=0;i<384u*192u;i++)saved[i]=v[24u*384u+i];
        chosen=graph_tools();
        for(i=0;i<384u*192u;i++)v[24u*384u+i]=saved[i];
        CW_sys_free(saved);CW_Bdisp_PutDisp_DD();
        /* Return the native action code selected by the TOOLS menu. */
        if(chosen){*out=chosen;return 0;}
    }
}

static int formatted_result_getkey(int *out)
{
    static const char *const labels[]={"Fraction / decimal","Fraction conversion","Engineering left","Engineering right"};
    int key,status,chosen;unsigned i;uint16_t *saved;
    volatile uint16_t *v=CW_GetVRAMAddress();
    for(;;){
        for(i=192u*384u;i<216u*384u;i++)v[i]=0xffff;
        CW_Bdisp_PutDisp_DD();
        status=CW_GetKey(&key);if(status)return status;
        if(key!=30068){*out=key;return 0;}
        saved=CW_sys_malloc(384u*192u*2u);if(!saved)return 1;
        for(i=0;i<384u*192u;i++)saved[i]=v[24u*384u+i];
        chosen=basic_result_menu("Tools",labels,4);
        for(i=0;i<384u*192u;i++)v[24u*384u+i]=saved[i];
        CW_sys_free(saved);CW_Bdisp_PutDisp_DD();
        if(chosen>=101&&chosen<=104){*out=chosen==101?30046:chosen==102?30026:chosen==103?31051:31052;return 0;}
    }
}

int basic_list_getkey(int *out){return formatted_result_getkey(out);}
int basic_table_getkey(int *out){return formatted_result_getkey(out);}

static int stats_result_type;
int basic_stats_enter(int type,int *error)
{
    int rc;stats_result_type=type;
    rc=CW_Runtime_StatisticsResultView(type,error);
    stats_result_type=0;return rc;
}
int basic_stats_getkey(int *out)
{
    static const char *const choices[]={"View Window"};
    int key,status,chosen;unsigned i;uint16_t *saved;
    volatile uint16_t *v=CW_GetVRAMAddress();
    for(;;){
        status=CW_GetKey(&key);if(status)return status;
        if(key!=30068){*out=key;return 0;}
        /* Action 30030 opens View Window for supported statistical result types. */
        if(stats_result_type>=9&&stats_result_type<=18){
            saved=CW_sys_malloc(384u*192u*2u);if(!saved)return 1;
            for(i=0;i<384u*192u;i++)saved[i]=v[24u*384u+i];
            chosen=basic_result_menu("Tools",choices,1);
            for(i=0;i<384u*192u;i++)v[24u*384u+i]=saved[i];
            CW_sys_free(saved);CW_Bdisp_PutDisp_DD();
            if(chosen==101){*out=30030;return 0;}
        }
    }
}

/* Use the selected dynamic variable when available, otherwise choose a
 * preferred candidate. Native services prepare and play the animation frames. */
typedef struct {
    uint8_t used[26];
    uint16_t occurrences,selected,distinct,last_function;
} DynaVariables;
typedef struct {
    uint8_t start[12],end[12],pitch[12];
    uint16_t playback,variable,frame,cycles;
} DynaCondition;
typedef char DynaVariablesSize[(sizeof(DynaVariables)==34)?1:-1];
typedef char DynaConditionSize[(sizeof(DynaCondition)==44)?1:-1];
enum {DYNA_AUTOPLAY=3,DYNA_FINITE_SETTING=0x24,DYNA_BUILD_FRAMES=1};

static unsigned dynamic_variable(const DynaVariables *vars,unsigned requested)
{
    unsigned i,preferred=0,first=0;
    for(i=0;i<26;i++){
        if(!vars->used[i])continue;
        if(requested==i+1)return requested;
        if(!first)first=i+1;
        if(vars->used[i]==2)preferred=i+1;
    }
    return preferred?preferred:first;
}
static void dynamic_defaults(DynaCondition *c)
{
    /* Decimal conversion supplies native 12-byte numbers, without embedding
     * firmware numeric constants or writing an intermediate MCS record. */
    CW_Number_FromDecimalString("1",c->start);
    CW_Number_FromDecimalString("5",c->end);
    CW_Number_FromDecimalString("1",c->pitch);
    c->playback=DYNA_AUTOPLAY;c->variable=1;c->frame=c->cycles=0;
}
static int dynamic_native_error;
void basic_dynamic_error(int code){dynamic_native_error=code;}
int basic_dynamic_enter(int wait,void *value,int *key)
{
    struct {uint32_t before;DynaCondition record;uint32_t after;} checked;
    DynaCondition *c=&checked.record;
    DynaVariables vars;
    int selected=0,rc,error=0,count=0,save_record,finite;
    unsigned variable;void **backing;
    (void)wait;*key=0;checked.before=checked.after=0x6badcafe;
    rc=CW_DynamicGraph_AnalyzeVariables(&vars,&selected);
    if(!rc){error=selected?0x14:0x45;goto fail;}

    /* The native reader collapses absent/unreadable records into error 4.
     * Preserve the existing recovery policy, but build defaults locally. */
    save_record=CW_DynamicGraph_LoadSettings(c)!=0;
    if(save_record)dynamic_defaults(c);
    variable=dynamic_variable(&vars,c->variable);
    if(!variable){error=0x45;goto fail;}
    save_record|=variable!=c->variable;
    c->variable=(uint16_t)variable;

    /* This returns the address of the OS frame-pointer slot, not its value.
     * It also checks the numeric range/pitch and binds the graph arena tail. */
    backing=CW_DynamicGraph_PrepareFrames(c,&count,&error);
    if(!backing||count<1||count>63){if(!error)error=4;goto fail;}
    /* Only persist repaired/default conditions, after validation. The writer
     * normalizes its numeric arguments in place. Playback is a local policy,
     * so BASIC execution does not overwrite the app's saved speed selection. */
    if(save_record&&CW_DynamicGraph_SaveSettings(c)){error=4;goto fail;}
    c->playback=DYNA_AUTOPLAY;c->frame=c->cycles=0;
    finite=CW_GetSetupSetting(DYNA_FINITE_SETTING);
    CW_SetSetupSetting(DYNA_FINITE_SETTING,1);
    dynamic_native_error=0;
    rc=CW_Runtime_DynamicGraphPlay
        (DYNA_BUILD_FRAMES,count,c,backing);
    CW_SetSetupSetting(DYNA_FINITE_SETTING,finite);
    if(checked.before!=0x6badcafe||checked.after!=0x6badcafe){error=0x4d;goto fail;}
    if(rc==-11){error=dynamic_native_error?dynamic_native_error:1;goto fail;}
    if(rc&&rc!=-1){error=rc>0?rc:4;goto fail;}
    *key=rc==-1?-1:0;return 1;
fail:
    return CW_BasicResult_SetError(error,value);
}

/* CG100 prefers native CaptXX.g4p. CG50's same CP image stream uses.g3p.
 * Only the legacy filename fallback is adapted; native validation/decoding
 * and rendering retain their original ABI and OS-owned capture buffer. */
int basic_capture_render(int number)
{
    uint16_t path[266];unsigned n;int rc,fd;
    struct {uint32_t before;uint8_t header[32],info[20];uint32_t after;} data;
    rc=CW_Capture_Recall(number);
    if(rc!=0x48)return rc;
    CW_Capture_BuildPath(1,number,path,266);
    for(n=0;n<266&&path[n];n++);
    if(n<4||n>=266||path[n-2]!='4')return 0x48;
    path[n-2]='3';
    fd=CW_Bfile_OpenFile_OS(path,1,0);
    if(fd<0)return 0x48;
    data.before=data.after=0x6badcafe;
    rc=CW_Capture_ReadHeader(fd,data.header);
    if(!rc)rc=CW_Capture_ReadImageInfo(fd,data.info);
    if(!rc){
        CW_Bfile_SeekFile_OS(fd,0);
        rc=CW_Capture_Decode(fd,(void *)(uintptr_t)0x8c077cc8);
        if(!rc)CW_Capture_DrawDecoded(1,data.info);
    }
    CW_Bfile_CloseFile_OS(fd);
    if(data.before!=0x6badcafe||data.after!=0x6badcafe)return 4;
    return rc?0x3e:0;
}
