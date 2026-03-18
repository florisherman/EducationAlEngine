#include "geometry.h"

void create_geometry() {
    create_buffer(sizeof(CUBE_VERTS), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                  g.vert_buf, g.vert_mem, CUBE_VERTS.data());
    create_buffer(sizeof(CUBE_INDICES), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                  g.idx_buf, g.idx_mem, CUBE_INDICES.data());
    create_buffer(sizeof(PLANE_VERTS), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                  g.plane_vert_buf, g.plane_vert_mem, PLANE_VERTS.data());
    create_buffer(sizeof(PLANE_INDICES), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                  g.plane_idx_buf, g.plane_idx_mem, PLANE_INDICES.data());
    create_buffer(sizeof(WALL_VERTS), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                  g.wall_vert_buf, g.wall_vert_mem, WALL_VERTS.data());
    create_buffer(sizeof(WALL_INDICES), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                  g.wall_idx_buf, g.wall_idx_mem, WALL_INDICES.data());
}
