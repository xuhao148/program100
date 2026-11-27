#ifndef CG100_BASIC_EDITOR_H
#define CG100_BASIC_EDITOR_H
#include "basic_catalog.h"
#include "basic_programs.h"
typedef struct {
    BasicTokenBuffer text;
    uint8_t name[9],header[10];
    size_t anchor,first_row;
    int selecting,overwrite,dirty;
    uint32_t native_before,native[0x105],native_after;
    int layout_valid;
} BasicEditor;
int basic_editor_open(BasicEditor *editor,const uint8_t *name,size_t offset);
void basic_editor_close(BasicEditor *editor);
int basic_editor_save(BasicEditor *editor);
int basic_editor_insert(BasicEditor *editor,uint16_t token);
int basic_editor_delete(BasicEditor *editor);
int basic_editor_paste(BasicEditor *editor,const uint8_t *data,size_t length);
int basic_editor_copy(BasicEditor *editor,uint8_t **data,size_t *length,int cut);
void basic_editor_toggle_overwrite(BasicEditor *editor);
int basic_editor_move(BasicEditor *editor,int key);
int basic_editor_draw(BasicEditor *editor);
void basic_editor_home_end(BasicEditor *editor,int end,int all);
int basic_editor_find(BasicEditor *editor,const uint8_t *needle,size_t length);
void basic_token_spelling(uint16_t code,char text[86]);
#endif
