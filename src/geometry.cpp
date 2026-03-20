#include "geometry.h"

GameMeshes game_meshes;

void create_game_meshes() {
    game_meshes.cube     = upload_mesh(CUBE_VERTS.data(), CUBE_VERTS.size(),
                                       CUBE_INDICES.data(), CUBE_INDICES.size());
    game_meshes.platform = upload_mesh(UNIT_CUBE_VERTS.data(), UNIT_CUBE_VERTS.size(),
                                       CUBE_INDICES.data(), CUBE_INDICES.size());
    game_meshes.coin     = upload_mesh(COIN_VERTS.data(), COIN_VERTS.size(),
                                       CUBE_INDICES.data(), CUBE_INDICES.size());
    game_meshes.plane    = upload_mesh(PLANE_VERTS.data(), PLANE_VERTS.size(),
                                       PLANE_INDICES.data(), PLANE_INDICES.size());
    game_meshes.walls    = upload_mesh(WALL_VERTS.data(), WALL_VERTS.size(),
                                       WALL_INDICES.data(), WALL_INDICES.size());
    game_meshes.billboard = upload_mesh(BILLBOARD_VERTS.data(), BILLBOARD_VERTS.size(),
                                        BILLBOARD_INDICES.data(), BILLBOARD_INDICES.size());
}
