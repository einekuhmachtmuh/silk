#ifndef SILK_RENDERER_INTERNAL_H
#define SILK_RENDERER_INTERNAL_H

#include "renderer.h"

void silk_renderer_update_camera(SilkRenderer *renderer, SilkCameraCB *constant_buffer, const float tint[4]);
int silk_renderer_upload_dynamic_mesh(ID3D11DeviceContext *context, ID3D11Buffer *buffer, const SilkMesh *mesh);
int silk_renderer_update_edge_shadow(SilkRenderer *renderer, const SilkMesh *skirt);

#endif
