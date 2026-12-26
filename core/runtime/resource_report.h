#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* 1-based, versioned snapshot. Called only on a requested diagnostic read.
   1..28 seven caches [live,peak,age_ms,released], 29..32 spatial,
   33..37 Bullet, 38..40 VM, 41..52 work, 53..68 four task counters. */
enum { FL_RESOURCE_BATCH=1386, FL_RESOURCE_COUNT=68 };
typedef struct {uint64_t field[FL_RESOURCE_COUNT+1];} FlResourceReport;
int fl_resource_report(FlResourceReport *result);
#ifdef __cplusplus
}
#endif
