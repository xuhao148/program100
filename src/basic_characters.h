#ifndef CG100_BASIC_CHARACTERS_H
#define CG100_BASIC_CHARACTERS_H
#include <stdint.h>
#include <stddef.h>
typedef struct {const char *label;const uint16_t *codes;size_t count;} BasicCharacterGroup;
size_t basic_character_group_count(void);
const BasicCharacterGroup *basic_character_group(size_t index);
/* Native character code, zero on cancel, negative on unsupported OS. */
int basic_character_select(void);
int basic_tools_menu(void);
void basic_character_home(uint16_t selected);
#endif
