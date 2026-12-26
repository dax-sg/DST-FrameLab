/* Ordered composition of common kernels and role-specific policy. */
#include "../engine/context.inc"
#include "../math/matrix_hash.inc"
#if !LJ_HASGCARENA
#include "../entities/post_update.inc"
#include "../entities/guid_lookup.inc"
#endif
#include "../spatial/grid.inc"
#include "../spatial/index.inc"
#include "../spatial/query.inc"
#include "../vm/dispatch.inc"
#include "../vm/leaves.inc"
#include "../vm/guards.inc"
#include "../vm/transforms.inc"
#include "../vm/animation.inc"
#include "../vm/light_network.inc"
#include "../vm/guarded_calls.inc"
#include "../vm/bridge_check.inc"
#include "../io/legacy_zip.inc"
#if !LJ_HASGCARENA
#include "../animation/lookup.inc"
#endif
#include "../vm/proxy.inc"
#if !LJ_HASGCARENA
#include "../net/replication.inc"
#include "../entities/update.inc"
#endif
#include "../net/variables.inc"
#if !LJ_HASGCARENA
#include "../physics/step.inc"
#include "../physics/integration.inc"
#include "../physics/shapes.inc"
#include "../physics/motion.inc"
#include "../physics/masks.inc"
#include "../physics/sync.inc"
#include "../net/visibility.inc"
#include "../spatial/invalidation.inc"
#include "../engine/session.inc"
#endif
