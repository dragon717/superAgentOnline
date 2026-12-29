#include "af/Api.h"
#include <stdio.h>
int main(void){
    af_context* ctx=af_create(AF_CHARACTER,2);
    af_texture_view v={0};af_mesh_view m={0};
    if(!ctx||!af_texture(ctx,0x4a51515171717171ull,77,93,&v))return 1;
    if(v.width!=77||v.height!=93||!v.field||!v.albedo||!v.normal||!v.roughness||!v.ao)return 2;
    if(af_texture(ctx,11,0,0,&v)||af_mesh_from_recipe(ctx,(const uint8_t*)"short",5,&m))return 3;
    af_destroy(ctx);puts("C ABI PASS");return 0;
}
