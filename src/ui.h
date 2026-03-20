#pragma once

#include <vulkan/vulkan.h>
#include <glm/glm.hpp>

void init_ui();
void cleanup_ui();

// Queue text for rendering this frame (screen coords, 0,0 = top-left)
void draw_text(const char* text, float x, float y, float scale,
               glm::vec4 color = {1.0f, 1.0f, 1.0f, 1.0f});

// Draw text centered horizontally at the given x position
void draw_text_centered(const char* text, float center_x, float y, float scale,
                        glm::vec4 color = {1.0f, 1.0f, 1.0f, 1.0f});

// Draw a filled rectangle (for backgrounds/panels)
void draw_rect(float x, float y, float width, float height,
               glm::vec4 color = {0.0f, 0.0f, 0.0f, 0.6f});

// Called during draw_frame() — builds vertex buffer, binds UI pipeline, draws all queued text
void render_ui(VkCommandBuffer command_buffer);
