#ifndef AETHERFORGE_ABI_H
#define AETHERFORGE_ABI_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct af_context af_context;
typedef struct af_mesh_view {
    size_t vertices,triangles;
    const float *x,*y,*z,*nx,*ny,*nz,*u,*v,*curvature;
    const uint8_t* material;
    const uint32_t* indices;
} af_mesh_view;
typedef struct af_texture_view {
    uint32_t width,height;
    const uint32_t* albedo;
    const uint32_t* normal;
    const uint8_t *roughness,*ao;
    const float* field;
} af_texture_view;
enum af_kind { AF_CHARACTER=1, AF_MONSTER=2 };
af_context* af_create(unsigned asset_kind,unsigned workers);
void af_destroy(af_context* ctx);
/* Buffers are borrowed until the next build on the same context or destroy. */
int af_texture(af_context*,uint64_t seed,unsigned width,unsigned height,af_texture_view*);
int af_texture_from_recipe(af_context*,const uint8_t* data,size_t bytes,unsigned width,unsigned height,af_texture_view*);
int af_mesh_from_recipe(af_context*,const uint8_t* data,size_t bytes,af_mesh_view*);
#ifdef __cplusplus
}
#endif
#endif
