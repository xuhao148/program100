#ifndef CG100_BASIC_SESSION_H
#define CG100_BASIC_SESSION_H
#include "basic_runtime.h"
/* Application-owned graphics backing storage. Compile this module and
 * its callers with the same BASIC_WORKSPACE_BYTES value. */
typedef struct {
    BasicRuntime runtime;
    uint32_t saved_graph_words[7];
    uint32_t guard_before[8];
    uint8_t *graph;
    uint32_t guard_after[8];
    int active;
} BasicSession;
int basic_session_begin(BasicSession *session);
int basic_session_begin_mpm(BasicSession *session,const uint32_t *loadinfo);
int basic_session_end(BasicSession *session);
int basic_screen_save(void);
void basic_screen_restore(void);
#endif
