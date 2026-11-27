#include "basic_editor.h"
#include "basic_session.h"
#include "basic_characters.h"
#include "basic_text_files.h"
#include "cw/program_api.h"
typedef struct {uint16_t cp;char text[86];} Line;
typedef struct {uint16_t cp,reserved;const char *text;} Ref;
typedef struct Item {uintptr_t label;uint32_t flags,value;struct Item *children;void *callback;} Item;
typedef struct {const Line *title,*body;Item *items;uint8_t title_rows,body_rows,visible_rows,selection;uint32_t flags;int key;} Menu;
static BasicSession session;
static BasicEditor editor;
static uint8_t *clipboard;
static size_t clipboard_length;
static uint8_t selected_name[9];
static BasicProgramInfo *home_programs;
static size_t home_count,home_index,home_first;
static uint8_t search_text[256];
static int exit_requested;
static int key_modifier;
static uint8_t last_text_file[512];
struct AppReport {
    uint32_t magic,stage,key,status,tag,saves,runs,operations,length,cursor,dirty,first_row,clip_length;
    int cleanup;
    uint8_t name[12],error_name[12];uint32_t error_offset;
    char formatted[128];uint8_t bytes[64];
};
volatile struct AppReport app_report;
__attribute__((noinline)) void app_checkpoint(void){__asm__ volatile("" ::: "memory");}
__attribute__((noinline)) void app_finished(void){__asm__ volatile("" ::: "memory");}
static void report(unsigned stage)
{
    unsigned i;app_report.stage=stage;app_report.length=(uint32_t)editor.text.length;
    app_report.cursor=(uint32_t)editor.text.cursor;app_report.dirty=(uint32_t)editor.dirty;
    app_report.first_row=(uint32_t)editor.first_row;app_report.clip_length=(uint32_t)clipboard_length;
    for(i=0;i<12;i++)app_report.name[i]=i<9?selected_name[i]:0;
    for(i=0;i<64;i++)app_report.bytes[i]=editor.text.data&&i<=editor.text.length?editor.text.data[i]:0;
    app_checkpoint();
}
static void copy(void *d,const void *s,size_t n)
{size_t i;for(i=0;i<n;i++)((uint8_t *)d)[i]=((const uint8_t *)s)[i];}
static int getkey(void)
{int key=0;key_modifier=CW_GetSetupSetting(0x14)&0xff;CW_GetKey(&key);app_report.key=(uint32_t)key;
 if(key==30003){exit_requested=1;return 30002;}return key;}
static void clear(void)
{size_t i;volatile uint16_t *v=CW_GetVRAMAddress();for(i=24*384;i<216*384;i++)v[i]=0xffff;}
static void print(int x,int y,const char *s)
{CW_PrintCXY(x,y,s,0,-1,0,0xffff,1,0);}
static void push(void){CW_Bdisp_PutDisp_DD();}
static int popup_lines(const Line *title,const Line *body,unsigned body_rows,const char *const *labels,unsigned count,uint32_t flags)
{
    Item items[17];Ref refs[16];unsigned i;
    if(count>16)return BASIC_BAD_INPUT;
    for(i=0;i<count;i++){refs[i]=(Ref){0,0,labels[i]};items[i]=(Item){(uintptr_t)(refs+i),4,101+i,0,0};}
    items[count]=(Item){0,0,0,0,0};
    {const Menu menu={title,body,items,1,(uint8_t)body_rows,(uint8_t)(count<5?count:5),0,flags,0};
    uint8_t status_a,status_b;uint32_t status=CW_DefineStatusAreaFlags(2,0,&status_a,&status_b);
    int enabled=CW_EnableStatusArea(1);
    int chosen=CW_RunPopupMenu(&menu);
    CW_RestoreStatusAreaFlags(3,status,&status_a,&status_b);
    CW_EnableStatusArea(enabled?0:3);CW_DisplayStatusArea();
    if(chosen==30003){exit_requested=1;return 30002;}return chosen;}
}
static int popup_style(const char *title,const char *const *labels,unsigned count,uint32_t flags)
{
    Line line;unsigned j;line.cp=0;
    for(j=0;j<85&&title[j];j++){line.text[j]=title[j];}
    line.text[j]=0;
    return popup_lines(&line,0,0,labels,count,flags);
}
static int popup(const char *title,const char *const *labels,unsigned count)
{return popup_style(title,labels,count,0x102);}
int basic_command_menu(int count,const char *const *text)
{
    Line title;unsigned i=0,j,width;int chosen,flags;
    uint16_t *saved;volatile uint16_t *pixels;
    /* The interpreter supplies a title followed by one to nine options.
     * Its label parser and jump target selection remain in the interpreter. */
    if(count<2||count>10||!text||!text[0])return 0;
    title.cp=0;
    while(i<85&&text[0][i]){
        width=CW_IsLeadByte((uint8_t)text[0][i])?2u:1u;
        if(i+width>85||(width==2&&!text[0][i+1]))break;
        for(j=0;j<width;j++){title.text[i]=text[0][i];i++;}
    }
    title.text[i]=0;
    saved=CW_sys_malloc(384u*192u*2u);if(!saved)return 0;
    pixels=CW_GetVRAMAddress();
    for(i=0;i<384u*192u;i++)saved[i]=pixels[24u*384u+i];
    flags=CW_Bkey_GetAllFlags();
    chosen=popup_lines(&title,0,0,text+1,(unsigned)count-1,0x102);
    CW_Bkey_SetAllFlags(flags);
    for(i=0;i<384u*192u;i++)pixels[24u*384u+i]=saved[i];
    CW_sys_free(saved);push();
    if(chosen>=101&&chosen<100+count)return chosen-100;
    /* The native popup reports both BACK and AC as cancellation. */
    return 0;
}
int basic_result_key(void){return getkey();}
int basic_result_menu(const char *title,const char *const *labels,unsigned count){return popup(title,labels,count);}
static void notice_kind(const char *title,int status,int error)
{
    static const char *const ok[]={"OK"};char code[18];unsigned n=0,i;uint32_t u;
    app_report.status=(uint32_t)status;
    clear();print(4,8,title);
    if(status){code[n++]='#';u=status<0?(uint32_t)(-status):(uint32_t)status;if(status<0)code[n++]='-';
        {unsigned start=n;do{code[n++]=(char)('0'+u%10);u/=10;}while(u);for(i=0;i<(n-start)/2;i++){
            char c=code[start+i];code[start+i]=code[n-1-i];code[n-1-i]=c;}}code[n]=0;print(4,42,code);}
    push();popup_style(title,ok,1,error?0x110:0x100);
}
static void notice(const char *title,int status){notice_kind(title,status,1);}
static void information(const char *title){notice_kind(title,0,0);}
static int confirm(const char *title)
{static const char *const choices[]={"Cancel","Delete"};return popup(title,choices,2)==102;}
static void restore_cursor_position(uint32_t column,uint32_t row)
{
    CW_TextCursor_Enable(0);
    /* Native applications can leave coordinates outside the text grid.
     * Restore their saved shadow values when the grid setter rejects them. */
    if(!CW_TextCursor_SetPosition((int)column,(int)row)){
        *(volatile uint32_t *)(uintptr_t)0x8c04dd40=column;
        *(volatile uint32_t *)(uintptr_t)0x8c04dd44=row;
    }
}
static int input(const char *title,uint8_t *text,size_t capacity,int hidden)
{
    BasicTokenBuffer b={text,capacity,0,0};int key,code,rc,accepted=0;
    size_t p,first_column=0;char display[43];uint32_t cursor[5],timer;
    CW_TextCursor_GetState(cursor);timer=*(volatile uint32_t *)(uintptr_t)0xfd801ca4;
    while(b.length+1<capacity&&text[b.length])b.length++;
    b.cursor=b.length;
    for(;;){size_t columns=0,column=0,at=0;
        CW_TextCursor_Enable(0);
        clear();print(4,8,title);
        for(p=0;p<b.cursor;columns++){uint8_t c=text[p++];if(CW_IsLeadByte(c)&&p<b.cursor)p++;}
        if(columns<first_column)first_column=columns;
        if(columns-first_column>20)first_column=columns-20;
        p=0;while(column<first_column&&p<b.length){uint8_t c=text[p++];if(CW_IsLeadByte(c)&&p<b.length)p++;column++;}
        for(column=0;column<21;column++){
            if(p<b.length){uint8_t c=text[p++];int two=CW_IsLeadByte(c)&&p<b.length;
                display[at++]=hidden?'*':(char)c;
                if(two){if(!hidden)display[at++]=(char)text[p];p++;}
            }else display[at++]=' ';
        }
        display[at]=0;
        CW_locate_OS(1,3);
        CW_Print_OS(display,0,0);
        print(4,166,"EXE");
        CW_locate_OS((int)(columns-first_column)+1,3);
        CW_TextCursor_SetStyle(0);CW_TextCursor_SetFlashControl(0);CW_TextCursor_Enable(1);
        push();report(3);key=getkey();CW_TextCursor_Enable(0);
        if(key==30002)break;
        if(key==30004){accepted=1;break;}
        if(key==30025){basic_token_backspace(&b);continue;}
        if(key==30020){if(b.cursor){p=0;while(p<b.cursor){size_t q=p+1+(CW_IsLeadByte(text[p])!=0);if(q>=b.cursor)break;p=q;}b.cursor=p;}continue;}
        if(key==30021){if(b.cursor<b.length)b.cursor+=1+(CW_IsLeadByte(text[b.cursor])!=0);continue;}
        code=key;
        if(key==30068)code=basic_character_select();
        if(code>0&&(code<0x7530||key==30068)&&code!=13&&code!=12){rc=basic_token_insert(&b,(uint16_t)code);if(rc)notice("Input full",rc);}
    }
    restore_cursor_position(cursor[0],cursor[1]);
    CW_TextCursor_SetStyle(cursor[2]);CW_TextCursor_SetFlashControl(timer);
    CW_TextCursor_Enable(cursor[3]);return accepted;
}
static int choose_program_matching(uint8_t name[9],const uint8_t *prefix)
{
    BasicProgramInfo *programs;Item *items;Ref *refs;size_t count=0,i,j,total,matched;int rc,chosen,initial=0;void *block;
    Line title={0,"Programs"};
    rc=basic_program_list(0,0,&count);if(rc&&rc!=BASIC_PROGRAM_BUFFER_SMALL)return rc;
    if(!count){information("No programs");return 0;}
    if(count>(0x7fffffffu-sizeof(Item))/(sizeof(BasicProgramInfo)+sizeof(Item)+sizeof(Ref)))return BASIC_PROGRAM_NO_MEMORY;
    total=count*(sizeof(BasicProgramInfo)+sizeof(Item)+sizeof(Ref))+sizeof(Item);
    block=CW_sys_malloc(total);if(!block)return BASIC_PROGRAM_NO_MEMORY;
    programs=block;items=(Item *)(programs+count);refs=(Ref *)(items+count+1);
    rc=basic_program_list(programs,count,&i);
    if(rc||i!=count){CW_sys_free(block);return rc?rc:BASIC_PROGRAM_BAD_RECORD;}
    if(prefix){matched=0;
        for(i=0;i<count;i++){for(j=0;j<8&&prefix[j]&&prefix[j]==programs[i].name[j];j++){}
            if(!prefix[j])programs[matched++]=programs[i];}
        count=matched;
        if(!count){CW_sys_free(block);information("Not found");return 0;}
    }
    for(i=1;i<count;i++){BasicProgramInfo value=programs[i];j=i;
        while(j){unsigned k;int order=0;for(k=0;k<9;k++){if(programs[j-1].name[k]!=value.name[k]){order=(int)programs[j-1].name[k]-(int)value.name[k];break;}if(!value.name[k])break;}
            if(order<=0)break;
            programs[j]=programs[j-1];j--;}
        programs[j]=value;
    }
    for(i=0;i<count;i++){refs[i]=(Ref){0,0,(const char *)programs[i].name};items[i]=(Item){(uintptr_t)(refs+i),4,(uint32_t)(0x10000+i),0,0};
        for(j=0;j<9&&programs[i].name[j]==selected_name[j];j++)if(!selected_name[j]){if(i<255)initial=(int)i+1;break;}
    }
    items[count]=(Item){0,0,0,0,0};report(6);
    {const Menu menu={&title,0,items,1,0,(uint8_t)(count<5?count:5),(uint8_t)initial,0x102,0};chosen=CW_RunPopupMenu(&menu);}
    if(chosen==30003)exit_requested=1;
    rc=0;if(chosen>=0x10000&&(size_t)(chosen-0x10000)<count){copy(name,programs[chosen-0x10000].name,9);rc=1;}
    CW_sys_free(block);return rc;
}
static void search_program(void)
{
    uint8_t query[9]={0},name[9];int rc;
    if(!input("Program name",query,sizeof query,0)||!query[0])return;
    rc=choose_program_matching(name,query);
    if(rc==1)copy(selected_name,name,9);else if(rc<0)notice("Search failed",rc);
}
static void delete_all_programs(void)
{
    BasicProgramInfo *programs;size_t count=0,n,i;int rc;
    if(!confirm("Delete all programs?"))return;
    rc=basic_program_list(0,0,&count);if(rc&&rc!=BASIC_PROGRAM_BUFFER_SMALL){notice("Delete failed",rc);return;}
    if(!count)return;
    if(count>0x7fffffffu/sizeof *programs){notice("Delete failed",BASIC_PROGRAM_NO_MEMORY);return;}
    programs=CW_sys_malloc(count*sizeof *programs);
    if(!programs){notice("Delete failed",BASIC_PROGRAM_NO_MEMORY);return;}
    rc=basic_program_list(programs,count,&n);
    if(!rc)for(i=0;i<n;i++){rc=basic_program_delete(programs[i].name);if(rc)break;app_report.operations++;}
    CW_sys_free(programs);selected_name[0]=0;
    if(rc)notice("Delete failed",rc);
}
static int save(void)
{
    int was_dirty=editor.dirty,rc=basic_editor_save(&editor);
    app_report.status=(uint32_t)rc;if(rc){notice("Save failed",rc);return 0;}
    if(was_dirty)app_report.saves++;
    return 1;
}
static int leave_editor(void)
{
    static const char *const choices[]={"Save","Discard","Cancel"};int chosen;
    if(!editor.dirty)return 1;
    chosen=popup("Save changes?",choices,3);
    return chosen==101?save():chosen==102;
}
static int unlock(const uint8_t name[9])
{
    BasicProgramInfo info;uint8_t password[9]={0};unsigned i;int rc;
    if((rc=basic_program_info(name,&info)))return rc;
    /* The MCS header stores eight password bytes; the program name is separate. */
    if(!info.header[0])return 1;
    if(!input("Password",password,sizeof password,1))return 0;
    for(i=0;i<8;i++){if(password[i]!=info.header[i]){notice("Password mismatch",0);return 0;}if(!password[i])return 1;}
    return 1;
}
static unsigned error_message(Line lines[3],uint16_t tag)
{
    /* ErrorDialog8015B780 scans84 four-word records at803AFA24.
     * These are the actual three displayed message IDs, not token names.
     * Resolve all nonempty lines through the built-in bank: MPM has no app bank.
     * Keep each native codepage with its text for the popup renderer. */
    const volatile uint32_t *records=(const volatile uint32_t *)(uintptr_t)0x803afa24;
    const char *message;unsigned i,j,k,n=0;int code=tag&0xfff;uint16_t cp;
    if((tag&0xf000)==0xf000)for(i=0;i<84;i++){
        if(records[4*i]!=(uint32_t)code)continue;
        for(k=1;k<=3;k++){
            message=0;cp=0;
            if(!CW_GetBuiltinMessage((int)records[4*i+k],&message,0,&cp)||!message||!message[0])continue;
            for(j=0;j<84&&message[j];j++){lines[n].text[j]=message[j];}
            lines[n].text[j]=0;lines[n].cp=cp;n++;
        }
        if(n)return n;
        break;
    }
    /* Unknown codes remain distinguishable instead of collapsing to ERROR. */
    {static const char hex[]="0123456789ABCDEF";static const char prefix[]="ERROR (";
        lines[0].cp=0;
        for(i=0;i<7;i++){lines[0].text[i]=prefix[i];}
        for(i=0;i<4;i++){lines[0].text[7+i]=hex[(tag>>(12-4*i))&15];}
        lines[0].text[11]=')';lines[0].text[12]=0;}
    return 1;
}
static int error_popup(uint16_t tag,const char *const *choices,unsigned count)
{
    Line lines[3];unsigned n=error_message(lines,tag);
    /* Centered native error heading and red icon; direct item return. */
    return popup_lines(lines,n>1?lines+1:0,n-1,choices,count,0x110);
}
static int open_editor_unlocked(const uint8_t name[9],size_t offset)
{
    int rc=basic_editor_open(&editor,name,offset);if(rc){notice("Open failed",rc);return 0;}
    /* Request the editor display mode before drawing. */
    CW_Graph_RequestLowColorDisplay(0);
    copy(selected_name,name,9);
    CW_SetSetupSetting(0x17,editor.header[8]==1?9:0);return 1;
}
static int open_editor(const uint8_t name[9],size_t offset)
{int rc=unlock(name);return rc==1?open_editor_unlocked(name,offset):0;}
/* Append right-aligned result text to the seven-row output context. */
static void result_line(const char *text,size_t length)
{
    uint8_t *w=session.runtime.workspace;uint32_t *row=(uint32_t *)(void *)(w+0x128);
    size_t i,p=0,columns=0,begin=0;unsigned r;
    while(p<length){uint8_t c=(uint8_t)text[p++];if(CW_IsLeadByte(c)&&p<length)p++;columns++;}
    while(columns>21&&begin<length){uint8_t c=(uint8_t)text[begin++];if(CW_IsLeadByte(c)&&begin<length)begin++;columns--;}
    if(*row<1||*row>8)*row=1;
    if(*row==8){
        for(i=0;i<6*42;i++)w[i]=w[i+42];
        for(i=0;i<6*21;i++)w[0x148+i]=w[0x148+i+21];
        *row=7;
    }
    r=(unsigned)(*row-1);for(i=0;i<42;i++)w[r*42+i]=' ';
    for(i=0;i<21;i++)w[0x148+r*21+i]=0;
    p=21-columns;
    for(i=begin;i<length&&p<42;i++)w[r*42+p++]=(uint8_t)text[i];
}
/* Split a 32-bit binary result into 16-character rows in the native
 * 24-pixel output font. */
static void binary_rows(char *text)
{
    unsigned n=0,i;while(text[n]=='0'||text[n]=='1')n++;
    if(n!=32||text[n])return;
    for(i=33;i>16;i--){text[i]=text[i-1];}
    text[16]=13;
}
static void done_overlay(void)
{
    const char *message=0;uint16_t codepage=0;
    /* MPM has no active app message bank, so the public message wrapper
     * can return without drawing. Resolve the built-in message directly. */
    CW_GetBuiltinMessage(0x911,&message,0,&codepage);
    if(!message||codepage)message="                 Done";
    CW_locate_OS(1,(int)*(uint32_t *)(void *)(session.runtime.workspace+0x128));
    CW_Print_OS(message,0,0);
}
/* Wait for physical key release before clearing the queued GetKey events.
 * Nonblocking GetKeyWait does not drain the separate event ring. */
static void run_key_boundary(void)
{
    const volatile uint16_t *keys=(const volatile uint16_t *)(uintptr_t)0xa44b0000;
    unsigned i;int held,row=0,column=0;uint16_t code=0;
    do{held=0;for(i=0;i<5;i++)held|=keys[i];}while(held);
    CW_GetKeyWait(&row,&column,1,0,1,&code);
    CW_Bkey_ClearEventQueue();
}
typedef struct {uint32_t flags,format[3],glyphs[5][3];int enabled;uint8_t a,b;char message[85];} RunStatus;
static void run_status_save(RunStatus *s)
{
    const char *text;unsigned i;
    s->flags=CW_DefineStatusAreaFlags(2,0,&s->a,&s->b);
    text=CW_StatusMessageControl(1,0,s->format);
    for(i=0;i<85;i++)s->message[i]=text[i];
    for(i=0;i<5;i++)CW_StatusGlyphControl(1,(int)i,s->glyphs[i]);
    s->enabled=CW_EnableStatusArea(1);
}
static void run_status_restore(const RunStatus *s)
{
    unsigned i;
    for(i=0;i<5;i++)CW_StatusGlyph_Set(2,(int)i,s->glyphs[i]);
    CW_StatusMessage_Set(2,s->message,s->format);
    CW_RestoreStatusAreaFlags(3,s->flags,&s->a,&s->b);
    CW_EnableStatusArea(s->enabled?0:3);
    CW_DisplayStatusArea();
}
static void run_status_begin(const uint8_t name[9])
{
    char text[85];unsigned i;for(i=0;i<85;i++)text[i]=i<8?(char)name[i]:0;
    /* Show the program name and calculation indicators while it runs. */
    CW_ClearStatusContent(0);
    /* The status area uses white text on a black background. */
    CW_DefineStatusMessage(text,1,7,0);
    CW_SetStatusAreaFlags(0x37b,1);
    CW_DisplayStatusArea();push();
}
static int run_body(int from_editor)
{
    BasicRunResult result;BasicProgramLocation location;BasicProgramInfo info;
    int rc,style=7,old3d,has_result,show_done,result_mode=0,base_mode;unsigned i;uint8_t extra=0,clear_text[]={0xf7,0x18,0};
    struct {uint32_t before;char text[256];uint32_t after;} formatted;
    static const char *const error_choices[]={"Go to","Exit"};
    if(from_editor&&!save())return from_editor;
    if((rc=basic_program_info(selected_name,&info))){notice("Run failed",rc);return from_editor;}
    /* Select the native execution display mode. */
    CW_GraphDisplayStateControl(0,0);
    CW_Bdisp_EnableColor(0);
    base_mode=info.header[8]==1;
    CW_Bkey_SetAllFlags(base_mode?0xe7:0xc6);
    CW_SetSetupSetting(0x17,info.header[8]==1?9:0);
    if((rc=basic_run(&session.runtime,clear_text,sizeof clear_text,&result))){notice("Run failed",rc);return from_editor;}
    run_status_begin(selected_name);
    rc=basic_run_named(&session.runtime,selected_name,&result,&location);
    app_report.runs++;app_report.status=(uint32_t)rc;app_report.tag=result.raw_tag;
    for(i=0;i<12;i++)app_report.error_name[i]=i<9&&location.available?location.name[i]:0;
    app_report.error_offset=location.token_offset;
    if(rc){notice("Run failed",rc);return from_editor;}
    if(!result.native_return){run_key_boundary();report(5);
        if(error_popup(result.raw_tag,error_choices,2)==101&&location.available){
            if(from_editor&&selected_name[0]&&editor.text.data){basic_editor_close(&editor);}
            return open_editor(location.name,location.token_offset);
        }
        return from_editor;
    }
    /* Completion kind at workspace+0x138 distinguishes a value (0), Done (1)
 * and terminal text (2). Terminal text must not be formatted as numeric zero. */
    style=*(int *)(void *)(session.runtime.workspace+0x13c);
    has_result=*(uint32_t *)(void *)(session.runtime.workspace+0x138)==0&&result.raw_tag!=0x12;
    show_done=*(uint32_t *)(void *)(session.runtime.workspace+0x138)==1;
    /* workspace+0x13C supplies conversion style; extra receives format state.
 * The native formatter expects an 86-byte text budget inside the guarded buffer. */
    formatted.before=formatted.after=0x6badcafe;
    for(i=0;i<sizeof formatted.text;i++)formatted.text[i]=0;
    if(has_result){
        old3d=CW_GetSetupSetting(0x3d);
        CW_FormatBasicResult(result.value,formatted.text,&style,&extra);
        result_mode=CW_GetSetupSetting(0x3d);
        if(base_mode)binary_rows(formatted.text);
        CW_SetSetupSetting(0x3d,old3d);
    }
    if(formatted.before!=0x6badcafe||formatted.after!=0x6badcafe){notice("Result failed",BASIC_WORKSPACE_CHANGED);return from_editor;}
    for(i=0;i<sizeof app_report.formatted;i++)app_report.formatted[i]=formatted.text[i];
    {uint8_t base[0x278];int action,changed=1,boundary=1;
    static const char *const tools[]={"Fraction / decimal","Fraction conversion","Engineering left","Engineering right"};
    static const char *const bases[]={"Hexadecimal","Decimal","Binary","Octal"};
    static const int radix[]={15,9,1,7};
    copy(base,session.runtime.workspace,sizeof base);
    for(;;){
        if(changed){size_t start=0,end=0;copy(session.runtime.workspace,base,sizeof base);
            if(has_result){
                while(end<sizeof formatted.text&&formatted.text[end]){
                    if(formatted.text[end]==13){result_line(formatted.text+start,end-start);
                        (*(uint32_t *)(void *)(session.runtime.workspace+0x128))++;start=end+1;}
                    if(CW_IsLeadByte((uint8_t)formatted.text[end])&&end+1<sizeof formatted.text&&formatted.text[end+1])end+=2;
                    else end++;
                }
                result_line(formatted.text+start,end-start);
            }
            /* Draw the localized Done message as an overlay, outside the interpreter
 * text buffer. */
            if(show_done&&*(uint32_t *)(void *)(session.runtime.workspace+0x128)==8){
                for(i=0;i<6*42;i++)session.runtime.workspace[i]=session.runtime.workspace[i+42];
                for(i=0;i<6*21;i++)session.runtime.workspace[0x148+i]=session.runtime.workspace[0x148+i+21];
                for(i=0;i<21;i++)session.runtime.workspace[0x148+6*21+i]=0;
                *(uint32_t *)(void *)(session.runtime.workspace+0x128)=7;
            }
            clear();CW_BasicOutput_Draw(session.runtime.workspace);
            if(show_done)done_overlay();
            run_status_begin(selected_name);
            changed=0;
        }
        push();report(4);if(boundary){run_key_boundary();boundary=0;}rc=getkey();if(rc==30004||rc==30002||rc==30015)break;
        if(rc==30029){if(from_editor)basic_editor_close(&editor);return 0;}
        action=rc;
        if(rc==30068&&has_result&&base_mode){rc=popup("Tools",bases,4);
            if(rc>=101&&rc<=104){CW_SetSetupSetting(0x17,radix[rc-101]);style=7;
                CW_FormatBasicResult(result.value,formatted.text,&style,&extra);
                binary_rows(formatted.text);
                for(i=0;i<sizeof app_report.formatted;i++)app_report.formatted[i]=formatted.text[i];
            }
            changed=1;continue;
        }
        if(rc==30068&&has_result){rc=popup("Tools",tools,4);
            action=rc==101?30046:rc==102?30026:rc==103?31051:rc==104?31052:0;changed=1;}
        if(has_result&&(action==30046||action==30026||action==31051||action==31052)){
            old3d=CW_GetSetupSetting(0x3d);CW_SetSetupSetting(0x3d,result_mode);
            if(action==30046||action==30026)(action==30046?CW_ToggleResultFractionDecimal:CW_ConvertResultFraction)(result.value,formatted.text,&extra,style);
            else CW_ShiftResultEngineering(result.value,formatted.text,action==31052,&extra);
            result_mode=CW_GetSetupSetting(0x3d);CW_SetSetupSetting(0x3d,old3d);
            if(formatted.before!=0x6badcafe||formatted.after!=0x6badcafe){notice("Result failed",BASIC_WORKSPACE_CHANGED);break;}
            for(i=0;i<sizeof app_report.formatted;i++){app_report.formatted[i]=formatted.text[i];}
            changed=1;
        }
    }}
    return from_editor;
}
static int run(int from_editor)
{
    int flags=CW_Bkey_GetAllFlags(),rc;RunStatus status;
    run_status_save(&status);rc=run_body(from_editor);
    run_key_boundary();CW_Bkey_SetAllFlags(flags);run_status_restore(&status);return rc;
}
static int create(void)
{
    uint8_t name[9]={0},header[10]={0},empty=0;BasicTokenBuffer text={name,9,0,0};
    static const char *const options[]={"Run","Base-N","Password","Characters"};
    static const char label[]="Program Name";char field[24];int key,code,rc,old_mode;
    unsigned i;old_mode=CW_GetSetupSetting(0x14)&0xff;
    CW_Bkey_SetModifierState(0x84);
again:
    for(;;){
        if(exit_requested){CW_Bkey_SetModifierState(old_mode);return 0;}
        clear();
        for(i=0;label[i];i++){char glyph[2]={label[i],0};CW_locate_OS((int)i+1,1);CW_PrintTokenString(glyph,1);}
        {unsigned at=0,p=0;for(i=0;i<8;i++){if(p<text.length){uint8_t c=name[p++];field[at++]=(char)c;if(CW_IsLeadByte(c)&&p<text.length)field[at++]=(char)name[p++];}else field[at++]=' ';}field[at++]=']';field[at]=0;}
        CW_locate_OS(1,2);CW_Print_OS("[",0,0);
        CW_Print_OS(field,0,0);
        CW_locate_OS(1,4);CW_Print_OS(header[8]?"Base-N":"Run",0,0);
        if(header[0]){CW_locate_OS(1,5);CW_Print_OS("Password: ********",0,0);}
        {unsigned p=0,columns=0;while(p<text.cursor){p+=1+(CW_IsLeadByte(name[p])!=0);columns++;}CW_locate_OS((int)columns+2,2);}
        CW_TextCursor_SetStyle(0);CW_TextCursor_SetFlashControl(0);CW_TextCursor_Enable(1);push();report(3);key=getkey();CW_TextCursor_Enable(0);
        if(key==30002){CW_Bkey_SetModifierState(old_mode);return 0;}
        if(key==30004){if(name[0])break;continue;}
        if(key==30025){basic_token_backspace(&text);continue;}
        if(key==30020){unsigned p=0,last=0;while(p<text.cursor){last=p;p+=1+(CW_IsLeadByte(name[p])!=0);}text.cursor=last;continue;}
        if(key==30021){if(text.cursor<text.length)text.cursor+=1+(CW_IsLeadByte(name[text.cursor])!=0);continue;}
        code=key;
        if(key==30068){int mode=key_modifier;rc=popup("Tools",options,4);code=0;
            if(rc==101||rc==102)header[8]=(uint8_t)(rc==102);
            else if(rc==103){uint8_t password[9]={0};copy(password,header,8);if(input("Password",password,9,1))copy(header,password,8);}
            else if(rc==104)code=basic_character_select();
            CW_Bkey_SetModifierState(mode);
        }
        if(code>0&&code<0x7530&&code!=13&&code!=12){rc=basic_token_insert(&text,(uint16_t)code);if(rc)notice("Name full",rc);}
    }
    CW_Bkey_SetModifierState(old_mode);
    rc=basic_program_write(name,header,&empty,1,0);
    if(rc){notice("Create failed",rc);CW_Bkey_SetModifierState(0x84);goto again;}
    app_report.operations++;return open_editor_unlocked(name,0);
}
static int home_refresh(void)
{
    BasicProgramInfo *p;size_t count=0,n,i,j;int rc;
    rc=basic_program_list(0,0,&count);if(rc&&rc!=BASIC_PROGRAM_BUFFER_SMALL)return rc;
    if(count>0x7fffffffu/sizeof *p)return BASIC_PROGRAM_NO_MEMORY;
    p=count?CW_sys_malloc(count*sizeof *p):0;
    if(count&&!p)return BASIC_PROGRAM_NO_MEMORY;
    if(count){rc=basic_program_list(p,count,&n);if(rc||n!=count){CW_sys_free(p);return rc?rc:BASIC_PROGRAM_BAD_RECORD;}}
    for(i=1;i<count;i++){BasicProgramInfo v=p[i];j=i;
        while(j){unsigned k;int order=0;for(k=0;k<9;k++){order=(int)p[j-1].name[k]-(int)v.name[k];if(order||!v.name[k])break;}
            if(order<=0)break;
            p[j]=p[j-1];j--;}p[j]=v;}
    if(home_programs)CW_sys_free(home_programs);
    home_programs=p;home_count=count;
    if(!count){home_index=home_first=0;selected_name[0]=0;return 0;}
    if(home_index>=count)home_index=count-1;
    for(i=0;i<count;i++){for(j=0;j<9&&p[i].name[j]==selected_name[j];j++)if(!selected_name[j]){home_index=i;break;}}
    copy(selected_name,p[home_index].name,9);return 0;
}
static void number(char *out,uint32_t v)
{unsigned n=0,i;do{out[n++]=(char)('0'+v%10);v/=10;}while(v);for(i=0;i<n/2;i++){char c=out[i];out[i]=out[n-1-i];out[n-1-i]=c;}out[n]=0;}
/* Describe the six-row viewport to the native scrollbar. */
static void home_scrollbar(void)
{
    struct {uint32_t minimum,maximum,visible,position,reserved;uint16_t x,y,h,w;} bar;
    bar.minimum=0;bar.maximum=home_count?(uint32_t)home_count:1;
    bar.visible=6;bar.position=(uint32_t)home_first;bar.reserved=0;
    bar.x=378;bar.y=0;bar.h=168;bar.w=6;
    /* home() has already cleared the whole content area, including the rail.
     * A partial last page is intentionally clipped by the native service. */
    CW_ScrollbarKnob(&bar);
}
static int home(void)
{
    /* Draw six rows with file icons, selection highlighting and record markers.
 * Stored size is displayed using (stored_size+23)&~3. */
    struct {uint32_t x,y,a,b,width,height;uint8_t kind,pad[3];const void *bitmap;uint8_t options[8];uint32_t last;} row;
    size_t i;int rc;char text[64],size[16],glyph[3];static const char title[]="Program List";
    if((rc=home_refresh()))return rc;
    /* Restore full color and request a black frame when returning to the list,
     * replacing any pending low-color display request. */
    CW_GraphDisplayStateControl(3,0x11);
    CW_GraphDisplayStateControl(1,0);
    clear();
    CW_locate_OS(1,1);
    for(i=0;title[i];i++){CW_locate_OS((int)i+1,1);glyph[0]=title[i];glyph[1]=0;CW_PrintTokenString(glyph,1);}
    if(home_index<home_first)home_first=home_index;
    if(home_index>=home_first+6)home_first=home_index-5;
    for(i=0;i<6&&home_first+i<home_count;i++){
        BasicProgramInfo *p=home_programs+home_first+i;unsigned base=p->header[8]==1;
        {size_t column,at=0,name_at=0,digits;
        number(size,(p->stored_bytes+23u)&~3u);for(digits=0;size[digits];digits++){}
        for(column=0;column<21;column++){
            if(column>=2&&column<11&&name_at<8&&p->name[name_at]){
                uint8_t c=p->name[name_at++];text[at++]=(char)c;
                if(CW_IsLeadByte(c)&&name_at<8)text[at++]=(char)p->name[name_at++];
            }else if(column==12&&p->header[0])text[at++]='*';
            else if(column==13&&base){text[at++]=(char)0xe5;text[at++]=(char)0xb5;}
            else if(column>=21-digits)text[at++]=size[column-(21-digits)];
            else text[at++]=column==14?':':' ';
        }text[at]=0;}

        CW_locate_OS(1,(int)i+2);
        CW_Print_OS(text,home_first+i==home_index,0);
        /* OS2.00 Memory data (.g4m) icons from SMEM_MapIconToExt:
         * normal/selected native resources, no embedded bitmap or cache. */
        row=(__typeof__(row)){18,(uint32_t)(24*(i+1)),0,0,18,24,2,{0,0,0},(const void *)(uintptr_t)(home_first+i==home_index?0x8041e044u:0x8041dce4u),{0,0,14,0,1,1,0,0},0};
        CW_Bdisp_WriteGraphVRAM_WB(&row);
    }
    if(!home_count){CW_locate_OS(1,4);CW_Print_OS("No programs",0,0);}
    home_scrollbar();push();report(1);return 0;
}
static void home_move(int key)
{
    size_t step=key==30052||key==30053?6:1;
    if(!home_count)return;
    if(key==30018||key==30052)home_index=home_index>=step?home_index-step:home_count-1;
    else home_index=home_index+step<home_count?home_index+step:0;
    copy(selected_name,home_programs[home_index].name,9);
}
static void home_password(void)
{
    BasicProgramInfo info;uint8_t password[9]={0},*data;size_t n;int rc;
    if(!home_count||unlock(selected_name)!=1)return;
    if(!input("New password",password,sizeof password,1))return;
    rc=basic_program_info(selected_name,&info);if(rc){notice("Read failed",rc);return;}
    data=CW_sys_malloc(info.payload_bytes);
    if(!data){notice("Password failed",BASIC_PROGRAM_NO_MEMORY);return;}
    rc=basic_program_read(selected_name,info.header,data,info.payload_bytes,&n);
    if(!rc){copy(info.header,password,8);rc=basic_program_write(selected_name,info.header,data,n,1);}
    CW_sys_free(data);
    if(rc)notice("Password failed",rc);else app_report.operations++;
}
static int search(BasicEditor *e)
{
    size_t n=0;int rc;
    if(!input("Search",search_text,sizeof search_text,0))return 0;
    while(n<sizeof search_text&&search_text[n]){uint8_t c=search_text[n++];if(CW_IsLeadByte(c))n++;}
    rc=basic_editor_find(e,search_text,n);if(rc==0)information("Not found");return rc;
}
static int edit_tools(void)
{
    static const char *const labels[]={"Run","Save","Characters","Catalog","Settings commands","Selection","Jump","Search","Insert / overwrite","Program list","Password","Run settings","Letter case","Base-N commands"};
    static const char *const selection_labels[]={"Start selection","Select all","Copy","Cut","Paste","Clear selection"};
    static const char *const jump_labels[]={"Top","Bottom","Line start","Line end"};
    int previous_modifier=key_modifier;
    int chosen=popup("Tools",labels,editor.header[8]==1?14:13),code=0,rc=0;
    switch(chosen){
    case 101:return run(1);
    case 102:save();break;
    case 103:code=basic_character_select();break;
    case 104:code=basic_catalog_select();break;
    case 105:code=basic_mode_select();break;
    case 106:chosen=popup("Selection",selection_labels,6);
        if(chosen==101){editor.anchor=editor.text.cursor;editor.selecting=1;}
        else if(chosen==102){editor.anchor=0;editor.text.cursor=editor.text.length;editor.selecting=1;}
        else if(chosen==103||chosen==104)rc=basic_editor_copy(&editor,&clipboard,&clipboard_length,chosen==104);
        else if(chosen==105&&clipboard_length)rc=basic_editor_paste(&editor,clipboard,clipboard_length);
        else if(chosen==106)editor.selecting=0;
        break;
    case 107:chosen=popup("Jump",jump_labels,4);if(chosen>=101&&chosen<=104)basic_editor_home_end(&editor,chosen==102||chosen==104,chosen<103);break;
    case 108:search(&editor);break;
    case 109:basic_editor_toggle_overwrite(&editor);break;
    case 110:if(leave_editor()){basic_editor_close(&editor);return 0;}break;
    case 111:{uint8_t password[9]={0};if(input("New password",password,sizeof password,1)){
        copy(editor.header,password,8);editor.dirty=1;
    }break;}
    case 112:{BasicRunResult result;rc=basic_settings_menu(&session.runtime,&result);if(rc>0)rc=0;break;}
    case 114:code=basic_base_select();break;
    case 113:/* Toggle the letter case of the keyboard mode captured before opening TOOLS. */
        if(previous_modifier==4||previous_modifier==8||previous_modifier==0x84||previous_modifier==0x88)
            CW_Bkey_SetModifierState(previous_modifier^0x0c);
        break;
    default:break;
    }
    if(code>0)rc=basic_editor_insert(&editor,(uint16_t)code);
    if(code==BASIC_UI_HOME)exit_requested=1;
    if(rc)notice("Edit failed",rc);
    else if(editor.dirty)save();
    return 1;
}
static void native_text_path(uint16_t path[520],const uint8_t filename[512])
{
    char full[520];static const char prefix[]="\\\\fls0\\";size_t i,n=0;
    if(filename[0]!='\\')for(i=0;prefix[i];i++)full[n++]=prefix[i];
    for(i=0;filename[i];i++)full[n++]=(char)filename[i];
    full[n]=0;
    CW_Bfile_StrToName_ncpy(path,full,519);path[519]=0;
}
static int text_path(uint16_t path[520],uint8_t filename[512])
{
    if(!input("File name",filename,512,0))return 0;
    if(!filename[0]){notice("File name required",0);return 0;}
    native_text_path(path,filename);
    return 1;
}
static size_t wide_length(const uint16_t *s)
{size_t n=0;while(s[n]&&s[n]!=0xffff)n++;return n;}
static int browse_text(uint16_t selected[520])
{
    typedef struct {uint16_t index,type;uint32_t size,data_size,property,address;} FileInfo;
    typedef struct {uint16_t name[268];char label[86];int directory;} File;
    static const uint16_t root[]={'\\','\\','f','l','s','0','\\',0};
    uint16_t directory[520],pattern[521],found[268],last[520];Line title={0,"Import text"},body;
    File *files=0,*grown;FileInfo info;Item *items=0;Ref *refs;size_t base=0,n,i,j,used,capacity,first;int h,rc,chosen,result=0,search_opened;
    copy(directory,root,sizeof root);last[0]=0;
    if(last_text_file[0]){
        native_text_path(last,last_text_file);
        for(i=0;last[i];i++)if(last[i]=='\\')base=i+1;
        if(base&&base<520){copy(directory,last,base*2);directory[base]=0;}
    }
    for(;;){
        base=wide_length(directory);copy(pattern,directory,(base+1)*2);pattern[base]='*';pattern[base+1]=0;
        h=-1;used=capacity=0;rc=CW_Bfile_FindFirst
            (pattern,&h,found,&info);
        search_opened=rc==0;
        /* Close the native search handle before entering the popup loop. */
        while(!rc){n=wide_length(found);
            if(n&&!(n==1&&found[0]=='.')&&!(n==2&&found[0]=='.'&&found[1]=='.')){
                int is_text=0;
                if(n>=4&&found[n-4]=='.'){
                    uint16_t a=found[n-3],b=found[n-2],c=found[n-1];
                    if(a>='A'&&a<='Z')a+=32;
                    if(b>='A'&&b<='Z')b+=32;
                    if(c>='A'&&c<='Z')c+=32;
                    is_text=a=='t'&&b=='x'&&c=='t';
                }
                if(info.type==0||is_text){
                    if(used==capacity){size_t bigger=capacity?capacity*2:16;
                        if(bigger>0x7fffffffu/sizeof(File)){rc=BASIC_PROGRAM_NO_MEMORY;break;}
                        grown=CW_sys_realloc(files,(int)(bigger*sizeof(File)));
                        if(!grown){rc=BASIC_PROGRAM_NO_MEMORY;break;}files=grown;capacity=bigger;
                    }
                    copy(files[used].name,found,n*2);files[used].name[n]=0;files[used].directory=info.type==0;
                    CW_Bfile_NameToStr_ncpy(files[used].label,files[used].name,84);
                    files[used].label[84]=0;
                    if(info.type==0){for(j=0;j<83&&files[used].label[j];j++){}files[used].label[j++]='\\';files[used].label[j]=0;}
                    used++;
                }
            }
            rc=CW_Bfile_FindNext(h,found,&info);
        }
        if(search_opened)CW_Bfile_FindClose(h);
        if(rc!=-1&&rc!=-14&&rc!=-16&&rc!=0){notice("Read failed",rc);goto done;}
        for(i=1;i<used;i++){File value=files[i];j=i;
            while(j){int order=files[j-1].directory==value.directory?0:value.directory-files[j-1].directory;
                if(!order){size_t k;for(k=0;k<86;k++){order=(int)(uint8_t)files[j-1].label[k]-(int)(uint8_t)value.label[k];if(order||!value.label[k])break;}}
                if(order<=0)break;
                files[j]=files[j-1];j--;}
            files[j]=value;
        }
        first=base>sizeof root/2-1?1:0;
        if(!used&&!first){notice("No text files",0);goto done;}
        if(used+first>(0x7fffffffu-sizeof(Item))/(sizeof(Item)+sizeof(Ref))){notice("Read failed",BASIC_PROGRAM_NO_MEMORY);goto done;}
        items=CW_sys_malloc((used+first)*(sizeof(Item)+sizeof(Ref))+sizeof(Item));
        if(!items){notice("Read failed",BASIC_PROGRAM_NO_MEMORY);goto done;}
        refs=(Ref *)(items+used+first+1);chosen=0;
        if(first){refs[0]=(Ref){0,0,".."};items[0]=(Item){(uintptr_t)refs,4,201,0,0};}
        for(i=0;i<used;i++){refs[i+first]=(Ref){0,0,files[i].label};items[i+first]=(Item){(uintptr_t)(refs+i+first),4,(uint32_t)(0x10000+i),0,0};
            if(last[0]){size_t k;for(k=0;k<base&&directory[k]==last[k];k++){}
                if(k==base){for(k=0;files[i].name[k]&&files[i].name[k]==last[base+k];k++){}
                    if(!files[i].name[k]&&!last[base+k]&&i+first<255)chosen=(int)(i+first+1);}}
        }
        items[used+first]=(Item){0,0,0,0,0};body.cp=0;
        CW_Bfile_NameToStr_ncpy(body.text,directory,85);body.text[85]=0;report(8);
        {const Menu menu={&title,&body,items,1,1,(uint8_t)(used+first<5?used+first:5),(uint8_t)chosen,0x102,0};chosen=CW_RunPopupMenu(&menu);}
        if(chosen==30003)exit_requested=1;
        if(chosen>=0x10000&&(size_t)(chosen-0x10000)<used){
            File *file=files+chosen-0x10000;n=wide_length(file->name);
            if(base+n+2>520){notice("Path too long",BASIC_BAD_INPUT);goto done;}
            if(!file->directory){copy(selected,directory,base*2);copy(selected+base,file->name,(n+1)*2);result=1;goto done;}
            copy(directory+base,file->name,n*2);directory[base+n]='\\';directory[base+n+1]=0;
        }else if(chosen==201||(chosen==30002&&first)){
            i=base-1;while(i>sizeof root/2-1&&directory[i-1]!='\\')i--;directory[i]=0;
        }else goto done;
        CW_sys_free(items);items=0;
        CW_sys_free(files);files=0;
    }
done:
    if(items)CW_sys_free(items);
    if(files)CW_sys_free(files);
    return result;
}
static int replace_confirmation(const char *title)
{static const char *const labels[]={"Cancel","Replace"};return popup(title,labels,2)==102;}
static void export_text(void)
{
    uint16_t path[520];uint8_t name[9],filename[512]={0};unsigned i,n=0;int rc;
    if(!home_count)return;
    copy(name,selected_name,9);
    if(unlock(name)!=1)return;
    for(i=0;i<8&&name[i];i++)filename[n++]=name[i];
    filename[n++]='.';filename[n++]='t';filename[n++]='x';filename[n++]='t';filename[n]=0;
    if(!text_path(path,filename))return;
    rc=basic_text_export(path,name,0);
    if(rc==BASIC_PROGRAM_EXISTS&&replace_confirmation("Replace file?"))rc=basic_text_export(path,name,1);
    app_report.status=(uint32_t)rc;
    if(rc&&rc!=BASIC_PROGRAM_EXISTS)notice("Export failed",rc);
    else if(!rc){copy(last_text_file,filename,512);copy(selected_name,name,9);app_report.operations++;}
}
static int import_text(void)
{
    uint16_t path[520];uint8_t filename[512],name[9]={0};int rc;
    if(!browse_text(path)||!input("Program name",name,sizeof name,0))return 0;
    CW_Bfile_NameToStr_ncpy((char *)filename,path,511);filename[511]=0;
    rc=basic_text_import(path,name,0);
    if(rc==BASIC_PROGRAM_EXISTS&&replace_confirmation("Replace program?")){
        if(unlock(name)!=1)return 0;
        rc=basic_text_import(path,name,1);
    }
    app_report.status=(uint32_t)rc;
    if(rc){if(rc!=BASIC_PROGRAM_EXISTS)notice("Import failed",rc);return 0;}
    copy(last_text_file,filename,512);app_report.operations++;return open_editor(name,0);
}
extern uint32_t stack_bottom[] __asm__("_stack_bottom");
int main(int signature,void *loadinfo)
{
    static const uint8_t app_name[9]="Program";
    static const char *const home_labels[]={"New program","Edit","Run","Copy program","Delete program","Rename program","Import text","Export text","Search program","Delete all","Password"};
    uint32_t saved_cursor[5],saved_cursor_timer;RunStatus app_status;int editing=0,key,chosen,rc,saved_flags,saved17,saved15,saved_color;uint8_t name[9],new_name[9];BasicProgramInfo info;size_t n;
    app_report.magic=0x41505031;
    for(n=0;n<8;n++)stack_bottom[n]=0x6badcafe;
    if((uint32_t)signature!=0x4d504d30){app_report.status=(uint32_t)BASIC_WRONG_OS;app_finished();return 1;}
    rc=basic_session_begin_mpm(&session,loadinfo);
    if(rc){
        app_report.status=(uint32_t)rc;
        if(rc==BASIC_HEAP_STATE){
            static const Line title={0,"Memory unavailable"};
            static const Line body[]={{0,"Open Calculate,"},{0,"then try again."}};
            static const char *const choices[]={"OK"};
            popup_lines(&title,body,2,choices,1,0x110);
        }else notice(rc==BASIC_WRONG_OS?"Unsupported firmware":"Cannot start",rc);
        app_finished();return 1;
    }
    saved_color=CW_Bdisp_IsColorEnabled();
    CW_Bdisp_EnableColor(1);
    saved_flags=CW_Bkey_GetAllFlags();
    CW_TextCursor_GetState(saved_cursor);
    saved_cursor_timer=*(volatile uint32_t *)(uintptr_t)0xfd801ca4;
    run_status_save(&app_status);
    CW_EnableStatusArea(0);
    run_status_begin(app_name);
    saved17=CW_GetSetupSetting(0x17);
    saved15=CW_GetSetupSetting(0x15);
    rc=basic_catalog_prepare();if(rc)notice("Catalog cache unavailable",rc);else basic_catalog_release();
    for(;;){
        if(exit_requested){if(!editing||leave_editor())break;exit_requested=0;}
        if(editing){rc=basic_editor_draw(&editor);if(rc){notice("Display failed",rc);break;}report(2);key=getkey();CW_TextCursor_Enable(0);
            if(key==30002){if(leave_editor()){basic_editor_close(&editor);editing=0;}continue;}
            if(key==30068){editing=edit_tools();continue;}
            if(key==30020||key==30021||key==30018||key==30023){basic_editor_move(&editor,key);continue;}
            if(key==30033){basic_editor_toggle_overwrite(&editor);continue;}
            if(key==30025){basic_editor_delete(&editor);if(editor.dirty)save();continue;}
            chosen=key==30100?basic_catalog_select():key==30037?basic_mode_select():key==30004?13:key;
            if(chosen==BASIC_UI_HOME)exit_requested=1;
            if(chosen>0&&(chosen<0x7530||key==30001||key==30100||key==30037)){
                rc=basic_editor_insert(&editor,(uint16_t)chosen);
                if(rc)notice("Edit failed",rc);else save();
            }
            continue;
        }
        if((rc=home())){notice("List failed",rc);break;}
        key=getkey();if(key==30002)break;
        if(key==30018||key==30023||key==30052||key==30053){home_move(key);continue;}
        if(key==30004){if(home_count)editing=run(0);continue;}
        if(key!=30068)continue;
        chosen=popup("Tools",home_labels,11);
        if(chosen==101){editing=create();continue;}
        if(chosen==107){editing=import_text();continue;}
        if(chosen==108){export_text();continue;}
        if(chosen==109){search_program();continue;}
        if(chosen==110){delete_all_programs();continue;}
        if(chosen==111){home_password();continue;}
        if(chosen<102||chosen>106)continue;
        if(!home_count){information("No programs");continue;}
        copy(name,selected_name,9);
        if(chosen==102){editing=open_editor(name,0);continue;}
        if(chosen==103){editing=run(0);continue;}
        if(chosen==105){if(confirm("Delete program?")){rc=basic_program_delete(name);if(rc)notice("Delete failed",rc);else {selected_name[0]=0;app_report.operations++;}}continue;}
        if(chosen==106){new_name[0]=0;if(input("New name",new_name,sizeof new_name,0)){
            rc=basic_program_rename(name,new_name);if(rc)notice("Rename failed",rc);
            else {copy(selected_name,new_name,9);app_report.operations++;}
        }continue;}
        if((rc=unlock(name))!=1){if(rc<0)notice("Open failed",rc);continue;}
        rc=basic_program_info(name,&info);if(rc){notice("Read failed",rc);continue;}
        new_name[0]=0;if(!input("Copy to",new_name,sizeof new_name,0))continue;
        {uint8_t *data=CW_sys_malloc(info.payload_bytes);
        if(!data){notice("Copy failed",BASIC_PROGRAM_NO_MEMORY);continue;}
        rc=basic_program_read(name,info.header,data,info.payload_bytes,&n);
        if(!rc)rc=basic_program_write(new_name,info.header,data,n,0);
        CW_sys_free(data);if(rc)notice("Copy failed",rc);else app_report.operations++;}
    }
    if(home_programs)CW_sys_free(home_programs);
    basic_catalog_release();
    basic_editor_close(&editor);if(clipboard)CW_sys_free(clipboard);
    CW_SetSetupSetting(0x17,saved17);
    CW_SetSetupSetting(0x15,saved15);
    CW_Bkey_SetAllFlags(saved_flags);
    restore_cursor_position(saved_cursor[0],saved_cursor[1]);
    CW_TextCursor_SetStyle(saved_cursor[2]);
    CW_TextCursor_Enable(saved_cursor[3]);
    CW_TextCursor_SetFlashControl(saved_cursor_timer);
    /* Replace pending display requests and commit the saved entering mode
 * before returning to MPM. */
    CW_GraphDisplayStateControl(3,saved_color?0x10:0);
    CW_GraphDisplayStateControl(1,0);
    run_status_restore(&app_status);
    app_report.cleanup=basic_session_end(&session);for(n=0;n<8;n++)if(stack_bottom[n]!=0x6badcafe)app_report.cleanup=BASIC_WORKSPACE_CHANGED;report(0);app_finished();return app_report.cleanup;
}
