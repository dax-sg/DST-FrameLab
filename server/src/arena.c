/* Compile the same adaptations using the separate arena VM headers.
 * Only the configuration selected by LuaJIT2 is allowed to start. */
#define LUAJIT_ENABLE_GCARENA 1
#include "framelab.c"
