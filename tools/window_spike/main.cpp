// Spike: nothing but GLFW, the game's window hints, a GL clear and a swap. No custom window procedure, no
// size limits, no settings. Maximise it (title bar button, double click, Win+Up) and compare with the game.
#include <GLFW/glfw3.h>
#include <glad/gl.h>

#include <cstdio>

int main() {
    if (glfwInit() == GLFW_FALSE) {
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
    GLFWwindow* window = glfwCreateWindow(1024, 768, "window_spike", nullptr, nullptr);
    if (window == nullptr) {
        std::fprintf(stderr, "cannot create the window\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    gladLoadGL(glfwGetProcAddress);
    glfwSwapInterval(1);
    while (glfwWindowShouldClose(window) == GLFW_FALSE) {
        glfwPollEvents();
        glClearColor(0.2F, 0.3F, 0.4F, 1.0F);
        glClear(GL_COLOR_BUFFER_BIT);
        glfwSwapBuffers(window);
    }
    glfwTerminate();
    return 0;
}
