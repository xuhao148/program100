#include "basic_editor.h"
#include "cw/program_api.h"
#define EDITOR_VISIBLE_ROWS 7u
/* Token editor with 21 columns and seven visible rows. The OS provides
 * token expansion, bracket colors, glyph rendering and cursor support. */
static size_t next(const BasicTokenBuffer *b,size_t p)
{return p<b->length?p+1+(CW_IsLeadByte(b->data[p])!=0):p;}
static size_t previous(const BasicTokenBuffer *b,size_t p)
{size_t a=0,z=0;while(a<p){z=a;a=next(b,a);}return z;}
static int reserve(BasicTokenBuffer *b,size_t n)
{
    uint8_t *p;size_t size=b->capacity?b->capacity:256;
    if(n<=b->capacity)return 0;
    if(n>0x7fffffffu)return BASIC_PROGRAM_NO_MEMORY;
    while(size<n){if(size>0x3fffffffu){size=n;break;}size*=2;}
    p=CW_sys_realloc(b->data,(int)size);
    if(!p)return BASIC_PROGRAM_NO_MEMORY;
    b->data=p;b->capacity=size;return 0;
}
static int selection(const BasicEditor *e,size_t *lo,size_t *hi)
{
    *lo=e->text.cursor;*hi=*lo;
    if(!e->selecting||e->anchor==*lo)return 0;
    if(e->anchor<*lo)*lo=e->anchor;else *hi=e->anchor;
    return 1;
}
static void erase(BasicEditor *e,size_t lo,size_t hi)
{
    size_t i;for(i=hi;i<=e->text.length;i++)e->text.data[i-hi+lo]=e->text.data[i];
    e->text.length-=hi-lo;e->text.cursor=lo;e->selecting=0;e->dirty=1;e->layout_valid=0;
}
int basic_editor_open(BasicEditor *e,const uint8_t *name,size_t offset)
{
    BasicProgramInfo info;size_t n,p=0;unsigned i;int rc;
    if((rc=basic_program_info(name,&info)))return rc;
    if((rc=reserve(&e->text,info.payload_bytes+1)))return rc;
    if((rc=basic_program_read(name,e->header,e->text.data,e->text.capacity,&n)))return rc;
    /* MCS alignment zeroes follow the true terminator. F7 00 is a token. */
    while(p<n&&e->text.data[p]){
        uint8_t c=e->text.data[p++];
        if(CW_IsLeadByte(c)){if(p>=n)return BASIC_PROGRAM_BAD_RECORD;p++;}
    }
    if(p>=n)return BASIC_PROGRAM_BAD_RECORD;
    e->text.length=p;e->text.cursor=0;
    while(e->text.cursor<p){size_t q=next(&e->text,e->text.cursor);if(q>offset)break;e->text.cursor=q;}
    for(i=0;i<9;i++)e->name[i]=info.name[i];
    e->anchor=e->text.cursor;e->first_row=0;e->selecting=e->overwrite=e->dirty=0;e->layout_valid=0;return 0;
}
static void native_release(BasicEditor *e)
{
    CW_BasicEditor_ReleaseLayout(e->native);
    e->layout_valid=0;
}
void basic_editor_close(BasicEditor *e)
{
    native_release(e);
    if(e->text.data)CW_sys_free(e->text.data);
    e->text=(BasicTokenBuffer){0,0,0,0};
}
/* Initialize native token expansion and colors without rebuilding the screen
 * (ctx[21]=0 and fifth argument=0). */
static int native_prepare(BasicEditor *e)
{
    unsigned i;int line=2,rc;
    if(e->layout_valid)return 0;
    native_release(e);
    for(i=0;i<sizeof e->native/sizeof e->native[0];i++)e->native[i]=0;
    e->native_before=e->native_after=0x6badcafe;
    rc=CW_BasicEditor_InitializeLayout
        (e->native,&line,e->text.data,1,0);
    if(e->native_before!=0x6badcafe||e->native_after!=0x6badcafe)return BASIC_WORKSPACE_CHANGED;
    if(rc)return BASIC_PROGRAM_NO_MEMORY;
    e->layout_valid=1;return 0;
}
int basic_editor_save(BasicEditor *e)
{
    int rc;if(!e->dirty)return 0;
    rc=basic_program_write(e->name,e->header,e->text.data,e->text.length+1,1);
    if(!rc)e->dirty=0;
    return rc;
}
int basic_editor_paste(BasicEditor *e,const uint8_t *data,size_t length)
{
    size_t lo,hi,i,removed;int rc;
    selection(e,&lo,&hi);removed=hi-lo;
    if(length>0x7fffffffu-e->text.length)return BASIC_PROGRAM_NO_MEMORY;
    if((rc=reserve(&e->text,e->text.length-removed+length+1)))return rc;
    /* Reserve before erasing so OOM leaves selection and text intact. */
    if(removed)erase(e,lo,hi);
    for(i=e->text.length+1;i>lo;i--)e->text.data[i+length-1]=e->text.data[i-1];
    for(i=0;i<length;i++)e->text.data[lo+i]=data[i];
    e->text.length+=length;e->text.cursor=lo+length;e->selecting=0;e->dirty=1;e->layout_valid=0;return 0;
}
int basic_editor_insert(BasicEditor *e,uint16_t code)
{
    uint8_t bytes[2];size_t n,lo,hi;int rc;
    if(!code)return BASIC_BAD_INPUT;
    /* Resolve the variable key from setup 0x18. The general OS key helper also
 * checks the active application, which does not describe this editor. */
    if(code==30001){int variable=CW_GetSetupSetting(0x18);
        code=e->header[8]==1?0x1a:variable==1?0xce:variable==2?'T':0x90;
    }
    /* Base-N mode maps these mathematical keys to hexadecimal digits. */
    if(e->header[8]==1){switch(code){case 0x95:code=0x1b;break;case 0x85:code=0x1c;break;
        case 0x81:code=0x1d;break;case 0x82:code=0x1e;break;case 0x83:code=0x1f;break;}}
    /* In overwrite mode, EXE advances to the logical terminator and preserves
 * a display-pause terminator. */
    if(code==13&&e->overwrite&&!selection(e,&lo,&hi)){
        size_t p=e->text.cursor;
        while(p<e->text.length&&e->text.data[p]!=13&&e->text.data[p]!=12)p=next(&e->text,p);
        e->text.cursor=p;
        if(p<e->text.length&&e->text.data[p]==12)code=12;
    }
    n=code>255?2:1;
    bytes[0]=n==2?(uint8_t)(code>>8):(uint8_t)code;bytes[1]=(uint8_t)code;
    if(e->overwrite&&!selection(e,&lo,&hi)&&e->text.cursor<e->text.length){
        if((rc=reserve(&e->text,e->text.length+n+1)))return rc;
        e->anchor=next(&e->text,e->text.cursor);e->selecting=1;
    }
    return basic_editor_paste(e,bytes,n);
}
int basic_editor_delete(BasicEditor *e)
{
    size_t lo,hi;
    if(selection(e,&lo,&hi)){erase(e,lo,hi);return 0;}
    if(e->text.cursor)erase(e,previous(&e->text,e->text.cursor),e->text.cursor);
    return 0;
}
int basic_editor_copy(BasicEditor *e,uint8_t **data,size_t *length,int cut)
{
    size_t lo,hi,i;uint8_t *copy;
    if(!selection(e,&lo,&hi))return 0;
    copy=CW_sys_malloc(hi-lo);
    if(!copy)return BASIC_PROGRAM_NO_MEMORY;
    for(i=lo;i<hi;i++)copy[i-lo]=e->text.data[i];
    if(*data)CW_sys_free(*data);
    *data=copy;*length=hi-lo;if(cut)erase(e,lo,hi);return 0;
}
/* Rows contain 21 native glyph cells. Expanded tokens can span multiple cells. */
static void spelling(const BasicTokenBuffer *b,size_t p,char text[128])
{
    uint16_t code=b->data[p];
    if(next(b,p)-p==2)code=(uint16_t)((code<<8)|b->data[p+1]);
    CW_OpCodeToStr(code,text);
}
static void advance(int *column,size_t *row,const char *glyph)
{
    (*column)++;
    if(*column==21||glyph[0]==13||glyph[0]==12){*column=0;(*row)++;}
}
static void position(const BasicTokenBuffer *b,size_t at,int *column,size_t *row)
{
    size_t p,j;char text[128];*column=0;*row=0;
    for(p=0;p<at&&p<b->length;p=next(b,p)){
        spelling(b,p,text);
        for(j=0;text[j];){int width=CW_IsLeadByte((uint8_t)text[j])?2:1;
            advance(column,row,text+j);j+=(size_t)width;}
    }
}
void basic_editor_toggle_overwrite(BasicEditor *e)
{
    e->overwrite=!e->overwrite;
    CW_SetSetupSetting(0x15,e->overwrite?1:2);
}
int basic_editor_move(BasicEditor *e,int key)
{
    BasicTokenBuffer *b=&e->text;size_t p,row,target,best=b->cursor,dist=0xffffffffu;int column,wanted;
    if(key==30020){b->cursor=previous(b,b->cursor);return 0;}
    if(key==30021){b->cursor=next(b,b->cursor);return 0;}
    position(b,b->cursor,&wanted,&row);
    if(key==30018){if(!row)return 0;target=row-1;}else if(key==30023)target=row+1;else return BASIC_BAD_INPUT;
    column=0;row=0;
    for(p=0;;p=next(b,p)){
        if(row==target){size_t d=column>wanted?(size_t)(column-wanted):(size_t)(wanted-column);if(d<dist){best=p;dist=d;}}
        if(p==b->length||row>target)break;
        {char text[128];size_t j;spelling(b,p,text);
        for(j=0;text[j];){int width=CW_IsLeadByte((uint8_t)text[j])?2:1;
            advance(&column,&row,text+j);j+=(size_t)width;}}
    }
    b->cursor=best;return 0;
}
void basic_editor_home_end(BasicEditor *e,int end,int all)
{
    size_t p=e->text.cursor;
    if(all)p=end?e->text.length:0;
    else if(end){while(p<e->text.length&&e->text.data[p]!=13)p=next(&e->text,p);}
    else while(p&&e->text.data[previous(&e->text,p)]!=13)p=previous(&e->text,p);
    e->text.cursor=p;
}
int basic_editor_find(BasicEditor *e,const uint8_t *needle,size_t length)
{
    size_t p,i,start=next(&e->text,e->text.cursor);int wrapped=0;
    if(!length)return BASIC_BAD_INPUT;
    for(p=start;;){
        if(p+length<=e->text.length){for(i=0;i<length&&e->text.data[p+i]==needle[i];i++);if(i==length){
            size_t q=p;while(q<p+length)q=next(&e->text,q);
            if(q==p+length){e->text.cursor=p;e->selecting=0;return 1;}
        }}
        if(p==e->text.length){p=0;wrapped=1;}else p=next(&e->text,p);
        if(wrapped&&p>=start)break;
    }
    return 0;
}
static void editor_scrollbar(const BasicEditor *e,size_t end_row)
{
    struct {uint32_t start,maximum,height,position,mode;uint16_t x,y,h,w;} bar;
    /* The logical scrollbar range includes the heading. Each additional
 * layout row contributes 24 units; coordinates begin below the status area. */
    bar.start=0;bar.height=192;bar.maximum=192;
    if(end_row+1>EDITOR_VISIBLE_ROWS)bar.maximum+=(uint32_t)(end_row+1-EDITOR_VISIBLE_ROWS)*24u;
    bar.position=(uint32_t)e->first_row*24u;bar.mode=0;
    bar.x=378;bar.y=0;bar.h=192;bar.w=6;
    CW_ScrollbarKnob(&bar);
}
int basic_editor_draw(BasicEditor *e)
{
    volatile uint16_t *v=CW_GetVRAMAddress();
    size_t p,j,row=0,cursor_row,last_row,max_first,lo,hi,i,display_cell=0;int column=0,cursor_column,last_column,rc;char text[128],glyph[3],title[12];
    uint8_t *colors;
    CW_TextCursor_Enable(0);
    if((rc=native_prepare(e)))return rc;
    colors=(uint8_t *)(uintptr_t)e->native[0x410/4];
    position(&e->text,e->text.cursor,&cursor_column,&cursor_row);
    position(&e->text,e->text.length,&last_column,&last_row);
    max_first=last_row+1>EDITOR_VISIBLE_ROWS?last_row+1-EDITOR_VISIBLE_ROWS:0;
    if(e->first_row>max_first)e->first_row=max_first;
    if(cursor_row<e->first_row)e->first_row=cursor_row;
    if(cursor_row>=e->first_row+EDITOR_VISIBLE_ROWS)e->first_row=cursor_row-(EDITOR_VISIBLE_ROWS-1);
    for(i=24*384;i<216*384;i++)v[i]=0xffff;
    for(j=0;j<9&&e->name[j];j++)title[j]=(char)e->name[j];
    if(e->dirty)title[j++]='*';
    title[j]=0;
    /* Draw the native striped Program heading. */
    CW_DrawProgramHeader(title,0);
    selection(e,&lo,&hi);
    for(p=0;p<e->text.length&&row<e->first_row+EDITOR_VISIBLE_ROWS;p=next(&e->text,p)){
        spelling(&e->text,p,text);
        for(j=0;text[j];){int width=CW_IsLeadByte((uint8_t)text[j])?2:1;
            glyph[0]=text[j];glyph[1]=width==2?text[j+1]:0;glyph[2]=0;
            if(row>=e->first_row&&row<e->first_row+EDITOR_VISIBLE_ROWS){
                CW_locate_OS(column+1,(int)(row-e->first_row)+2);
                if(p>=lo&&p<hi){/* native text printer supports selection inversion */
                    CW_Print_OS(glyph,1,0);
                }else CW_PrintTokenString(glyph,colors[display_cell]);
            }
            advance(&column,&row,glyph);display_cell++;j+=(size_t)width;
        }
    }
    editor_scrollbar(e,last_row);
    CW_locate_OS(cursor_column+1,(int)(cursor_row-e->first_row)+2);
    /* The cursor style selects insert or overwrite; reset its flash phase
 * after positioning it. */
    CW_SetSetupSetting(0x15,e->overwrite?1:2);
    CW_TextCursor_SetStyle(e->overwrite?0x10:0);
    CW_TextCursor_Enable(1);
    CW_TextCursor_SetFlashControl(0);
    CW_Bdisp_PutDisp_DD();return 0;
}
