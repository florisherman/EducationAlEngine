#include "engine.h"

constexpr float BOX_SPEED = 2.0f;

static void key_callback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        return;
    }

    bool on = (action != GLFW_RELEASE);
    switch (key) {
        case GLFW_KEY_W: g.box_vel.z = on ? -BOX_SPEED : 0.0f; break;
        case GLFW_KEY_S: g.box_vel.z = on ?  BOX_SPEED : 0.0f; break;
        case GLFW_KEY_A: g.box_vel.x = on ? -BOX_SPEED : 0.0f; break;
        case GLFW_KEY_D: g.box_vel.x = on ?  BOX_SPEED : 0.0f; break;
        default: break;
    }
}

void init_window() {
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    g.window = glfwCreateWindow(WIN_W, WIN_H, APP_NAME, nullptr, nullptr);
    if (!g.window) die("glfwCreateWindow failed");
    glfwSetKeyCallback(g.window, key_callback);
}
