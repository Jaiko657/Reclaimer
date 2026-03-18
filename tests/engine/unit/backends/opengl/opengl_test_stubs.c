#include "GLFW/glfw3.h"
#include "engine/core/input/input.h"

#include <stdbool.h>
#include <stddef.h>
#include <sys/types.h>

typedef struct GLFWwindow {
    int dummy;
} GLFWwindow;

static GLFWwindow g_window;
static double g_time_now = 0.0;
static int g_key_state[512];
static int g_mouse_state[8];
static double g_cursor_x = 0.0;
static double g_cursor_y = 0.0;
static int g_glfw_inited = 1;
static int g_window_should_close = 0;
static int g_framebuffer_w = 800;
static int g_framebuffer_h = 600;
static int g_swap_interval = -1;
static int g_destroy_calls = 0;
static int g_poll_calls = 0;
static int g_make_current_calls = 0;
static int g_hint_count = 0;
static int g_hint_keys[16];
static int g_hint_values[16];
static int g_readlink_mode = 0;
static int g_chdir_calls = 0;
static char g_cwd_buf[256] = "/tmp/opengl_stub_cwd";

void opengl_stub_reset(void)
{
    g_time_now = 0.0;
    for (int i = 0; i < 512; ++i) g_key_state[i] = GLFW_RELEASE;
    for (int i = 0; i < 8; ++i) g_mouse_state[i] = GLFW_RELEASE;
    g_cursor_x = 0.0;
    g_cursor_y = 0.0;
    g_glfw_inited = 1;
    g_window_should_close = 0;
    g_framebuffer_w = 800;
    g_framebuffer_h = 600;
    g_swap_interval = -1;
    g_destroy_calls = 0;
    g_poll_calls = 0;
    g_make_current_calls = 0;
    g_hint_count = 0;
    g_readlink_mode = 0;
    g_chdir_calls = 0;
}

GLFWwindow* opengl_stub_window(void)
{
    return &g_window;
}

void opengl_stub_set_time(double t)
{
    g_time_now = t;
}

void opengl_stub_set_key(int key, int pressed)
{
    if (key >= 0 && key < 512) g_key_state[key] = pressed ? GLFW_PRESS : GLFW_RELEASE;
}

void opengl_stub_set_mouse(int button, int pressed)
{
    if (button >= 0 && button < 8) g_mouse_state[button] = pressed ? GLFW_PRESS : GLFW_RELEASE;
}

void opengl_stub_set_cursor(double x, double y)
{
    g_cursor_x = x;
    g_cursor_y = y;
}

void opengl_stub_set_glfw_init_result(int ok) { g_glfw_inited = ok; }
void opengl_stub_set_window_should_close(int v) { g_window_should_close = v; }
void opengl_stub_set_framebuffer_size(int w, int h) { g_framebuffer_w = w; g_framebuffer_h = h; }
void opengl_stub_set_readlink_mode(int mode) { g_readlink_mode = mode; }
int opengl_stub_swap_interval(void) { return g_swap_interval; }
int opengl_stub_destroy_calls(void) { return g_destroy_calls; }
int opengl_stub_poll_calls(void) { return g_poll_calls; }
int opengl_stub_make_current_calls(void) { return g_make_current_calls; }
int opengl_stub_chdir_calls(void) { return g_chdir_calls; }
int opengl_stub_hint_count(void) { return g_hint_count; }
int opengl_stub_hint_key(int idx) { return (idx >= 0 && idx < g_hint_count) ? g_hint_keys[idx] : -1; }
int opengl_stub_hint_value(int idx) { return (idx >= 0 && idx < g_hint_count) ? g_hint_values[idx] : -1; }

int glfwInit(void) { return g_glfw_inited; }
void glfwTerminate(void) {}
void glfwWindowHint(int hint, int value)
{
    if (g_hint_count < (int)(sizeof(g_hint_keys) / sizeof(g_hint_keys[0]))) {
        g_hint_keys[g_hint_count] = hint;
        g_hint_values[g_hint_count] = value;
        g_hint_count++;
    }
}
GLFWwindow* glfwCreateWindow(int width, int height, const char* title, void* monitor, void* share)
{
    (void)title;
    (void)monitor;
    (void)share;
    g_framebuffer_w = width;
    g_framebuffer_h = height;
    return &g_window;
}
void glfwDestroyWindow(GLFWwindow* window) { (void)window; g_destroy_calls++; }
void glfwMakeContextCurrent(GLFWwindow* window) { (void)window; g_make_current_calls++; }
void glfwSwapInterval(int interval) { g_swap_interval = interval; }
void glfwGetFramebufferSize(GLFWwindow* window, int* width, int* height)
{
    (void)window;
    if (width) *width = g_framebuffer_w;
    if (height) *height = g_framebuffer_h;
}
int glfwWindowShouldClose(GLFWwindow* window) { (void)window; return g_window_should_close; }
void glfwPollEvents(void) { g_poll_calls++; }

double glfwGetTime(void)
{
    return g_time_now;
}

int glfwGetKey(GLFWwindow* window, int key)
{
    (void)window;
    if (key < 0 || key >= 512) return GLFW_RELEASE;
    return g_key_state[key];
}

int glfwGetMouseButton(GLFWwindow* window, int button)
{
    (void)window;
    if (button < 0 || button >= 8) return GLFW_RELEASE;
    return g_mouse_state[button];
}

void glfwGetCursorPos(GLFWwindow* window, double* xpos, double* ypos)
{
    (void)window;
    if (xpos) *xpos = g_cursor_x;
    if (ypos) *ypos = g_cursor_y;
}

ssize_t readlink(const char* path, char* buf, size_t bufsz)
{
    (void)path;
    if (g_readlink_mode == 0) return -1;
    const char* fake = "/tmp/game_debug";
    size_t n = 15;
    if (bufsz <= n) n = bufsz > 0 ? bufsz - 1 : 0;
    for (size_t i = 0; i < n; ++i) buf[i] = fake[i];
    return (ssize_t)n;
}

int chdir(const char* path)
{
    (void)path;
    g_chdir_calls++;
    return 0;
}

char* getcwd(char* buf, size_t size)
{
    if (!buf || size == 0) return NULL;
    size_t i = 0;
    while (g_cwd_buf[i] != '\0' && i + 1 < size) {
        buf[i] = g_cwd_buf[i];
        i++;
    }
    buf[i] = '\0';
    return buf;
}

bool input_backend_key_to_glfw_code(input_key key, int* out_code, bool* out_mouse)
{
    if (!out_code || !out_mouse) return false;
    *out_mouse = false;
    switch (key) {
    case INPUT_KEY_A:
        *out_code = 65;
        return true;
    case INPUT_KEY_MOUSE_LEFT_BUTTON:
        *out_mouse = true;
        *out_code = GLFW_MOUSE_BUTTON_LEFT;
        return true;
    default:
        return false;
    }
}
