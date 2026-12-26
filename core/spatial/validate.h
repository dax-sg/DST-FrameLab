#pragma once
#include "cache.h"
/* No VM, global state or stored Lua values. Caller owns the live grid and
 * serializes capture/validation within the current world epoch. */
#ifdef __cplusplus
extern "C" {
#endif
int fl_grid_capture(FlRepeat*, const FlRepeatKey*, const SjMsvcSpatialCell*, const SjMsvcSpatialCell*);
int fl_grid_validate(FlRepeat*, const FlRepeatKey*, const SjMsvcSpatialCell*, const SjMsvcSpatialCell*);
#ifdef __cplusplus
}
#endif
