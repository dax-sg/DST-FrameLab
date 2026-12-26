#include "matrix.h"
#ifndef FL_V8_LINK
#include "matrix.c"
#endif
static int sj_srv_install_opt3_mat4(int *out_mul, int *out_tr)
{
  static const uint8_t sig_mul[16] = {
    0x4c, 0x8b, 0xdc, 0x48, 0x81, 0xec, 0xb8, 0x00,
    0x00, 0x00, 0xf3, 0x0f, 0x10, 0x5a, 0x34, 0xf3
  };
  static const uint8_t sig_tr[16] = {
    0x4c, 0x8b, 0xdc, 0x48, 0x81, 0xec, 0x98, 0x00,
    0x00, 0x00, 0x8b, 0x02, 0xf3, 0x0f, 0x10, 0x6a
  };
  uintptr_t orig_mul = 0, orig_tr = 0;

  *out_mul = sj_srv_install_detour(g_srv_rvas->core.mat4_mul, sig_mul, sizeof(sig_mul), 10,
                                   (uintptr_t)sj_srv_mat4_mul, &orig_mul,
                                   "Matrix4x4::Multiply");
  *out_tr  = sj_srv_install_detour(g_srv_rvas->core.mat4_transpose, sig_tr, sizeof(sig_tr), 10,
                                   (uintptr_t)sj_srv_mat4_transpose, &orig_tr,
                                   "Matrix4x4::Transpose");
  return (*out_mul || *out_tr);
}

