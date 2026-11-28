#include <GLFW/glfw3.h>
#include <GL/gl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CLAY_IMPLEMENTATION
#include "clay/clay.h"

static GLFWwindow* window = NULL;
static int window_width = 1200;
static int window_height = 720;

void ButtonComponent(Clay_String buttonText) {
  CLAY_AUTO_ID({.layout = {.padding = CLAY_PADDING_ALL(8)},
                .backgroundColor = {200, 200, 200, 255}}) {
    CLAY_TEXT(buttonText);
  }
}

static void error_callback(int error, const char* description) {
  fprintf(stderr, "GLFW Error: %s\n", description);
}

static void mouse_button_callback(GLFWwindow* window, int button, int action,
                                  int mods) {
  double x, y;
  glfwGetCursorPos(window, &x, &y);
  Clay_SetPointerState((Clay_Vector2){(float)x, (float)y},
                       action == GLFW_PRESS);
}

static void scroll_callback(GLFWwindow* window, double xoffset,
                            double yoffset) {
  Clay_UpdateScrollContainers(
      true, (Clay_Vector2){(float)xoffset, (float)yoffset}, 0.1);
}

/* ---------- Measure text (простая реализация) ---------- */
static Clay_Dimensions measure_text(Clay_StringSlice text,
                                    Clay_TextElementConfig* config,
                                    void* userData) {
  (void)userData;
  // Простая оценка: ~0.6px на символ при fontSize 16
  float charWidth = config->fontSize * 0.6f;
  float height = config->fontSize * 1.2f;
  return (Clay_Dimensions){
      .width = text.length * charWidth,
      .height = height};
}

/* ---------- OpenGL-рендер Clay-команд ---------- */
static void clay_render_gl(Clay_RenderCommandArray* renderCommands,
                           int fbHeight) {
  for (int i = 0; i < renderCommands->length; i++) {
    Clay_RenderCommand* cmd = Clay_RenderCommandArray_Get(renderCommands, i);

    // Flip Y: Clay использует top-left origin, OpenGL — bottom-left
    float x = (float)cmd->boundingBox.x;
    float y = (float)fbHeight - cmd->boundingBox.y;
    float w = (float)cmd->boundingBox.width;
    float h = (float)cmd->boundingBox.height;

    switch (cmd->commandType) {

    case CLAY_RENDER_COMMAND_TYPE_RECTANGLE: {
      const Clay_RectangleRenderData* data = &cmd->renderData.rectangle;

      glColor4f(data->backgroundColor.r / 255.0f,
                data->backgroundColor.g / 255.0f,
                data->backgroundColor.b / 255.0f,
                data->backgroundColor.a / 255.0f);
      glBegin(GL_TRIANGLE_FAN);
      glVertex2f(x, y);
      glVertex2f(x + w, y);
      glVertex2f(x + w, y - h);
      glVertex2f(x, y - h);
      glEnd();
      break;
    }

    case CLAY_RENDER_COMMAND_TYPE_BORDER: {
      const Clay_BorderRenderData* data = &cmd->renderData.border;

      glColor4f(data->color.r / 255.0f, data->color.g / 255.0f,
                data->color.b / 255.0f, data->color.a / 255.0f);

      // Top
      glBegin(GL_LINES);
      glVertex2f(x, y - data->width.top);
      glVertex2f(x + w, y - data->width.top);
      glEnd();
      // Bottom
      glBegin(GL_LINES);
      glVertex2f(x, y - h + data->width.bottom);
      glVertex2f(x + w, y - h + data->width.bottom);
      glEnd();
      // Left
      glBegin(GL_LINES);
      glVertex2f(x + data->width.left, y);
      glVertex2f(x + data->width.left, y - h);
      glEnd();
      // Right
      glBegin(GL_LINES);
      glVertex2f(x + w - data->width.right, y);
      glVertex2f(x + w - data->width.right, y - h);
      glEnd();
      break;
    }

    case CLAY_RENDER_COMMAND_TYPE_TEXT: {
      const Clay_TextRenderData* data = &cmd->renderData.text;

      // Текст: пока рисуем цветной прямоугольник-заглушку
      glColor4f(data->textColor.r / 255.0f, data->textColor.g / 255.0f,
                data->textColor.b / 255.0f, data->textColor.a / 255.0f);
      glBegin(GL_TRIANGLE_FAN);
      glVertex2f(x, y);
      glVertex2f(x + w, y);
      glVertex2f(x + w, y - h);
      glVertex2f(x, y - h);
      glEnd();
      break;
    }

    case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START: {
      // Scissor region: scissor координаты bottom-left
      int sx = (int)cmd->boundingBox.x;
      int sy = fbHeight - (int)(cmd->boundingBox.y + cmd->boundingBox.height);
      int sw = (int)cmd->boundingBox.width;
      int sh = (int)cmd->boundingBox.height;
      if (sw > 0 && sh > 0) {
        glScissor(sx, sy, sw, sh);
        glEnable(GL_SCISSOR_TEST);
      }
      break;
    }

    case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END:
      glDisable(GL_SCISSOR_TEST);
      break;

    case CLAY_RENDER_COMMAND_TYPE_IMAGE:
    case CLAY_RENDER_COMMAND_TYPE_OVERLAY_COLOR_START:
    case CLAY_RENDER_COMMAND_TYPE_OVERLAY_COLOR_END:
    case CLAY_RENDER_COMMAND_TYPE_CUSTOM:
      // Пока не реализовано
      break;
    }
  }
}

int run_app(void) {
  glfwSetErrorCallback(error_callback);

  // Принудительно используем X11 (Wayland + OpenGL Core Profile = проблемы)
  glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);

  if (!glfwInit()) {
    fprintf(stderr, "Failed to initialize GLFW\n");
    return EXIT_FAILURE;
  }
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  window = glfwCreateWindow(window_width, window_height, "C-Chat", NULL, NULL);
  if (!window) {
    fprintf(stderr, "Failed to create GLFW window\n");
    glfwTerminate();
    return EXIT_FAILURE;
  }
  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);

  glfwSetMouseButtonCallback(window, mouse_button_callback);
  glfwSetScrollCallback(window, scroll_callback);

  uint32_t min_size = Clay_MinMemorySize();
  void* memory = malloc(min_size);
  if (!memory) {
    fprintf(stderr, "Failed to allocate memory\n");
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_FAILURE;
  }
  Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(min_size, memory);

  Clay_Context* ctx = Clay_Initialize(
      arena, (Clay_Dimensions){(float)window_width, (float)window_height},
      (Clay_ErrorHandler){.errorHandlerFunction = NULL});
  if (!ctx) {
    fprintf(stderr, "Failed to initialize Clay\n");
    free(memory);
    glfwDestroyWindow(window);
    glfwTerminate();
    return EXIT_FAILURE;
  }

  // Устанавливаем функцию измерения текста (после инициализации контекста)
  Clay_SetMeasureTextFunction(measure_text, NULL);

  while (!glfwWindowShouldClose(window)) {
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    window_width = width;
    window_height = height;

    glfwPollEvents();

    Clay_SetLayoutDimensions((Clay_Dimensions){(float)width, (float)height});
    Clay_BeginLayout();
    CLAY(CLAY_ID("OuterContainer"),
         {.layout = {.sizing = {.width = CLAY_SIZING_GROW(0),
                                 .height = CLAY_SIZING_GROW(0)},
                      .padding = {16, 16, 16, 16},
                      .childGap = 16},
           .backgroundColor = {200, 200, 200, 255}}) {
          CLAY_TEXT(CLAY_STRING("THIS IS TEXT"), { .fontSize = 16});
          }

    Clay_RenderCommandArray renderCommands = Clay_EndLayout(0.1);

    glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    clay_render_gl(&renderCommands, height);

    glfwSwapBuffers(window);
  }
  glfwDestroyWindow(window);
  glfwTerminate();
  free(memory);
  return EXIT_SUCCESS;
}
