#pragma once

#include <cstdio>
#include <cstdlib>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "common/trackball.h"

struct CameraState {
  trackball tb;
  int active_view = 0;   // 0 = trackball, 1..N = cameraman (active_view - 1)
  int num_cameramen = 0;
  glm::mat4 proj{1.0f};
  glm::mat4 view{1.0f};
};

// Returns the view matrix for a cameraman in normalized world space
inline glm::mat4 cameraman_view_matrix(const glm::mat4 &cm_frame,
                                       const glm::mat4 &world_norm) {
  glm::mat4 cam_world = glm::mat4(glm::mat3(cm_frame)); // pure rotation (scale = 1)
  glm::vec3 eye_world = glm::vec3(cm_frame[3]) + glm::vec3(0.f, 2.0f, 0.f);
  cam_world[3] = world_norm * glm::vec4(eye_world, 1.f);
  return glm::inverse(cam_world);
}

inline CameraState &get_camera_state() {
  static CameraState state;
  return state;
}

inline void get_cursor_framebuffer_pos(GLFWwindow *window, double xpos,
                                       double ypos, double &out_x,
                                       double &out_y) {
  int win_w = 0, win_h = 0, fb_w = 0, fb_h = 0;
  glfwGetWindowSize(window, &win_w, &win_h);
  glfwGetFramebufferSize(window, &fb_w, &fb_h);
  out_x = (win_w > 0) ? xpos * (static_cast<double>(fb_w) / win_w) : xpos;
  out_y = (win_h > 0) ? ypos * (static_cast<double>(fb_h) / win_h) : ypos;
}

inline void framebuffer_size_callback(GLFWwindow * /*window*/, int width, int height) {
  glViewport(0, 0, width, height);
  if (height > 0) {
    get_camera_state().proj = glm::perspective(
        glm::radians(45.f), static_cast<float>(width) / static_cast<float>(height),
        0.005f, 10.f);
  }
}

inline void cursor_position_callback(GLFWwindow *window, double xpos, double ypos) {
  auto &cam = get_camera_state();
  if (cam.active_view != 0)
    return;
  double fx = 0.0, fy = 0.0;
  get_cursor_framebuffer_pos(window, xpos, ypos, fx, fy);
  cam.tb.mouse_move(cam.proj, cam.view, fx, fy);
}

inline void mouse_button_callback(GLFWwindow *window, int button, int action,
                                  int /*mods*/) {
  auto &cam = get_camera_state();
  if (cam.active_view != 0)
    return;
  if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
    double xpos = 0.0, ypos = 0.0, fx = 0.0, fy = 0.0;
    glfwGetCursorPos(window, &xpos, &ypos);
    get_cursor_framebuffer_pos(window, xpos, ypos, fx, fy);
    cam.tb.mouse_press(cam.proj, cam.view, fx, fy);
  } else if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_RELEASE) {
    cam.tb.mouse_release();
  }
}

inline void scroll_callback(GLFWwindow * /*window*/, double xoffset, double yoffset) {
  auto &cam = get_camera_state();
  if (cam.active_view != 0)
    return;
  cam.tb.mouse_scroll(xoffset, yoffset);
}

inline void key_callback(GLFWwindow *window, int key, int /*scancode*/,
                         int action, int /*mods*/) {
  if (action == GLFW_PRESS && key == GLFW_KEY_C) {
    auto &cam = get_camera_state();
    int total_views = 1 + cam.num_cameramen;
    cam.active_view = (cam.active_view + 1) % total_views;

    if (cam.active_view == 0) {
      glfwSetWindowTitle(window, "CarOusel - Trackball");
    } else {
      char title[64];
      std::snprintf(title, sizeof(title), "CarOusel - Cameraman %d", cam.active_view);
      glfwSetWindowTitle(window, title);
    }
  }
}

// Initializes GLFW window, OpenGL context, and camera matrices
inline GLFWwindow *init_window_and_camera(int width, int height, const char *title) {
  if (!glfwInit())
    return nullptr;

  glfwWindowHint(GLFW_SAMPLES, 4);
#if defined(__APPLE__)
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

  GLFWwindow *window = glfwCreateWindow(width, height, title, nullptr, nullptr);
  if (!window) {
    glfwTerminate();
    return nullptr;
  }

  if (glfwRawMouseMotionSupported())
    glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);

  glfwSetCursorPosCallback(window, cursor_position_callback);
  glfwSetMouseButtonCallback(window, mouse_button_callback);
  glfwSetScrollCallback(window, scroll_callback);
  glfwSetKeyCallback(window, key_callback);
  glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
  glfwMakeContextCurrent(window);

#if !defined(__APPLE__)
  if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
    std::fprintf(stderr, "Failed to initialize GLAD\n");
    glfwDestroyWindow(window);
    glfwTerminate();
    return nullptr;
  }
#endif

  int fb_w = width, fb_h = height;
  glfwGetFramebufferSize(window, &fb_w, &fb_h);
  glViewport(0, 0, fb_w, fb_h);

  auto &cam = get_camera_state();
  cam.tb.reset();
  cam.tb.set_center_radius(glm::vec3(0.f), 1.f);
  cam.active_view = 0;
  cam.proj = glm::perspective(glm::radians(45.f),
                              static_cast<float>(fb_w) / static_cast<float>(fb_h),
                              0.005f, 10.f);
  cam.view = glm::lookAt(glm::vec3(0.f, 1.f, 1.5f), glm::vec3(0.f),
                         glm::vec3(0.f, 1.f, 0.f));

  return window;
}
