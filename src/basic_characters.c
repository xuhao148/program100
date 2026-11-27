#include "basic_characters.h"
#include "basic_runtime.h"
#include "character_data.h"
#include "cw/program_api.h"
/* Native popup descriptors use the 32-bit SH ABI. */
typedef struct {uint16_t codepage;char text[86];} PopupLine;
typedef struct {uint16_t codepage,reserved;const char *text;} PopupRef;
typedef struct {uintptr_t label;uint32_t flags,value;void *children,*callback;} PopupItem;
typedef struct {const PopupLine *title,*body;PopupItem *items;uint8_t title_rows,body_rows,visible_rows,initial_selection;uint32_t flags;int initial_key;} Popup;
typedef char popup_size[(sizeof(Popup)==24&&sizeof(PopupItem)==20&&sizeof(PopupRef)==8)?1:-1];
static unsigned selections[sizeof character_groups/sizeof character_groups[0]];
static int getkey(void){int key=0;CW_GetKey(&key);return key;}
static void print(int x,int y,const char *s,int foreground,int background)
{CW_PrintCXY(x,y,s,0,-1,foreground,background,1,0);}
static void clear(void)
{
    unsigned i;volatile uint16_t *v=CW_GetVRAMAddress();
    /* The VRAM pointer includes the status area. */
    for(i=24*384;i<216*384;i++)v[i]=0xffff;
}
static void push(void){CW_Bdisp_PutDisp_DD();}
static void encode(uint16_t code,char text[3])
{if(code>255){text[0]=(char)(code>>8);text[1]=(char)code;text[2]=0;}else{text[0]=(char)code;text[1]=0;text[2]=0;}}
static void prepare_characters(void)
{
    unsigned i;
    for(i=0;i<26;i++){char_group_4[i]=(uint16_t)(0xe741+i);char_group_4[26+i]=(uint16_t)(0xe761+i);}
    for(i=0;i<94;i++)char_group_5[i]=(uint16_t)(0x21+i);
}
size_t basic_character_group_count(void){prepare_characters();return sizeof character_groups/sizeof character_groups[0];}
const BasicCharacterGroup *basic_character_group(size_t i)
{return i<basic_character_group_count()?character_groups+i:0;}
void basic_character_home(uint16_t selected)
{
    char text[3];clear();print(2,2,"Characters",0,0xffff);
    if(selected){encode(selected,text);print(18,54,text,0,0xffff);}
    print(2,166,"TOOLS",0,0xffff);push();
}
int basic_tools_menu(void)
{
    static const PopupLine title={0,"Tools"};
    static const PopupRef label={0,0,"Characters"};
    PopupItem items[]={{(uintptr_t)&label,0x1004,101,0,0},{0,0,0,0,0}};
    const Popup menu={&title,0,items,1,0,1,0,0x102,0};
    if(!basic_os_supported())return BASIC_WRONG_OS;
    return CW_RunPopupMenu(&menu);
}
static int category(void)
{
    static const PopupLine title={0,"Characters"};
    PopupItem items[sizeof character_groups/sizeof character_groups[0]+1];
    PopupRef labels[sizeof character_groups/sizeof character_groups[0]];
    size_t i,n=basic_character_group_count();int chosen;
    for(i=0;i<n;i++) {
        labels[i].codepage=labels[i].reserved=0;labels[i].text=character_groups[i].label;
        items[i]=(PopupItem){(uintptr_t)(labels+i),4,(uint32_t)(101+i),0,0};
    }
    items[n]=(PopupItem){0,0,0,0,0};
    {
        const Popup menu={&title,0,items,1,0,5,0,0x102,0};
        chosen=CW_RunPopupMenu(&menu);
    }
    return chosen==30003?-30:chosen>=101&&chosen<101+(int)n?chosen-101:-1;
}
static void grid(const BasicCharacterGroup *g,unsigned selected,unsigned first_row)
{
    unsigned i;clear();print(2,2,g->label,0,0xffff);
    /* Character palettes use 19 columns and six visible rows.
 * Category lists use the native popup menu. */
    for(i=first_row*19;i<g->count&&i<(first_row+6)*19;i++) {
        unsigned x=(i%19)*20+2,y=(i/19-first_row)*25+28;char text[3];
        encode(g->codes[i],text);
        print((int)x,(int)y,text,i==selected?0xffff:0,i==selected?0:0xffff);
    }
    push();
}
int basic_character_select(void)
{
    int c,key,result=0,saved_flags;unsigned selected,first_row=0;const BasicCharacterGroup *g;
    if(!basic_os_supported())return BASIC_WRONG_OS;
    saved_flags=CW_Bkey_GetAllFlags();
    c=category();if(c<0){if(c==-30)result=-30;goto done;}
    g=character_groups+c;selected=selections[c];
    for(;;) {
        if(selected/19<first_row)first_row=selected/19;
        if(selected/19>=first_row+6)first_row=selected/19-5;
        grid(g,selected,first_row);key=getkey();
        if(key==30003){result=-30;break;}
        if(key==30004){selections[c]=selected;result=g->codes[selected];break;}
        if(key==30002){selections[c]=selected;break;}
        if(key==30020&&selected)selected--;
        else if(key==30021&&selected+1<g->count)selected++;
        else if(key==30018&&selected>=19)selected-=19;
        else if(key==30023&&selected+19<g->count)selected+=19;
    }
done:
    /* Restore the keyboard mode that was active before the palette opened. */
    CW_Bkey_SetAllFlags(saved_flags);
    return result;
}
