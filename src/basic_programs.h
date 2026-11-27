#ifndef CG100_BASIC_PROGRAMS_H
#define CG100_BASIC_PROGRAMS_H
#include "basic_runtime.h"

#define BASIC_PROGRAM_HEADER_BYTES 10u
#define BASIC_PROGRAM_NAME_BYTES 8u

typedef struct {
    uint8_t name[9];
    uint8_t flags[4];
    uint32_t stored_bytes;
    uint32_t payload_bytes; /* Includes the OS record's alignment padding. */
    /* password bytes 0..7, mode byte 8 (0 Run / 1 Base-N), byte 9 reserved. */
    uint8_t header[BASIC_PROGRAM_HEADER_BYTES];
} BasicProgramInfo;

typedef struct {
    uint8_t name[9];
    uint32_t token_offset;
    int available;
} BasicProgramLocation;

enum { BASIC_PROGRAM_BAD_NAME=-20, BASIC_PROGRAM_NOT_FOUND=-21,
       BASIC_PROGRAM_WRONG_TYPE=-22, BASIC_PROGRAM_EXISTS=-23,
       BASIC_PROGRAM_BUFFER_SMALL=-24, BASIC_PROGRAM_BAD_RECORD=-25,
       BASIC_PROGRAM_NO_MEMORY=-26 };

/* Negative codes above are wrapper failures; positive codes remain native MCS
 * status values. Names are native byte strings, not UTF-8/Unicode filenames. */
int basic_program_info(const uint8_t *name, BasicProgramInfo *info);
int basic_program_list(BasicProgramInfo *items,size_t capacity,size_t *count);
int basic_program_read(const uint8_t *name,uint8_t header[10],uint8_t *payload,
                       size_t capacity,size_t *payload_bytes);
/* Caller explicitly permits replacement. A NULL header preserves existing
 * metadata, or supplies a zero header for a new program. No delete-on-error. */
int basic_program_write(const uint8_t *name,const uint8_t header[10],
                        const uint8_t *payload,size_t payload_bytes,int replace);
int basic_program_delete(const uint8_t *name);
int basic_program_rename(const uint8_t *name,const uint8_t *new_name);
int basic_run_named(BasicRuntime *runtime,const uint8_t *name,
                    BasicRunResult *result,BasicProgramLocation *location);
#endif
