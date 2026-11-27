#ifndef CG100_BASIC_TEXT_FILES_H
#define CG100_BASIC_TEXT_FILES_H
#include "basic_programs.h"
/* Native CG50-compatible TXT, including ProgramMode RUN/BASE header.
 * A TXT import has no password; replacing a C7 preserves its password. */
int basic_text_export(const uint16_t *path,const uint8_t *name,int replace);
int basic_text_import(const uint16_t *path,const uint8_t *name,int replace);
#endif
