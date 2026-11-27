#ifndef CG100_BASIC_CATALOG_H
#define CG100_BASIC_CATALOG_H
#include "basic_runtime.h"
typedef struct {uint8_t *data;size_t capacity,length,cursor;} BasicTokenBuffer;
#define BASIC_UI_HOME (-30)
int basic_catalog_prepare(void);
void basic_catalog_release(void);
int basic_catalog_select(void); /* native token, -1 cancel, other negatives error */
int basic_base_select(void); /* Base-N commands: prefixes, bitwise logic, display */
int basic_mode_select(void); /* editor SET UP: select a command to insert */
int basic_frontend_tools_menu(void);
int basic_settings_menu(BasicRuntime *runtime,BasicRunResult *result);
int basic_angle_unit(void);
int basic_token_insert(BasicTokenBuffer *buffer,uint16_t code);
int basic_token_backspace(BasicTokenBuffer *buffer);
void basic_frontend_home(const BasicTokenBuffer *buffer);
void basic_token_spelling(uint16_t code,char text[86]);
#endif
