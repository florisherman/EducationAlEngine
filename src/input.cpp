#include "engine.h"

static bool keys[GLFW_KEY_LAST + 1] = {};

static void key_callback(GLFWwindow* window, int key, int /*scancode*/, int action, int /*mods*/) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GLFW_TRUE);
        return;
    }
    if (key >= 0 && key <= GLFW_KEY_LAST)
        keys[key] = (action != GLFW_RELEASE);
}

bool key_held(int key) {
    return (key >= 0 && key <= GLFW_KEY_LAST) ? keys[key] : false;
}

void init_window() {
    glfwInit();
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
    g.window = glfwCreateWindow(WIN_W, WIN_H, APP_NAME, nullptr, nullptr);
    if (!g.window) die("glfwCreateWindow failed");
    glfwSetKeyCallback(g.window, key_callback);
}
