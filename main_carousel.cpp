#define NANOSVG_IMPLEMENTATION
#include "3dparty/nanosvg/src/nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "3dparty/nanosvg/src/nanosvgrast.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image.h>
#include <stb_image_write.h>

#ifndef GL_SILENCE_DEPRECATION
#define GL_SILENCE_DEPRECATION
#endif

#define GLFW_INCLUDE_GLCOREARB
#if defined(__APPLE__)
#include <OpenGL/gl3.h>
#else
#include <glad/glad.h>
#endif
#include <GLFW/glfw3.h>

#include <cstdlib>
#include <ctime>
#include <iostream>
#include <string>
#include <vector>

#include "common/carousel/carousel.h"
#include "common/carousel/carousel_loader.h"
#include "common/carousel/carousel_to_renderable.h"
#include "common/debugging.h"
#include "common/matrix_stack.h"
#include "common/renderable.h"
#include "common/shaders.h"
#include "common/simple_shapes.h"
#include "common/texture.h"

#define TINYGLTF_IMPLEMENTATION
#define TINYGLTF_NO_INCLUDE_STB_IMAGE
#define TINYGLTF_NO_INCLUDE_STB_IMAGE_WRITE
#include "common/gltf_loader.h"

#include "src/camera_input.h"
#include "src/gltf_model.h"
#include "src/scene_renderer.h"
#include "src/shadow_map.h"

int main(int /*argc*/, char ** /*argv*/) {
  srand(static_cast<unsigned int>(time(nullptr)));

  // Load track and populate cars
  race r;
  carousel_loader::load("map/map.svg", "map/terrain_256.png", r);
  for (int i = 0; i < 10; ++i) {
    float var = ((rand() % 100) / 100.0f) * 0.04f;
    r.add_car((static_cast<float>(i) / 10.0f) + var);
  }

  // Init window, OpenGL, and camera
  GLFWwindow *window = init_window_and_camera(800, 800, "CarOusel - Trackball");
  if (!window)
    return -1;
  get_camera_state().num_cameramen = static_cast<int>(r.cameramen().size());

  glEnable(GL_MULTISAMPLE);
  glEnable(GL_DEPTH_TEST);
  printout_opengl_glsl_info();

  // Build scene geometry
  renderable fram = shape_maker::frame();
  renderable r_track, r_terrain;
  r_track.create();
  game_to_renderable::to_track(r, r_track);
  r_terrain.create();
  game_to_renderable::to_heightfield(r, r_terrain);

  SunRay sun_ray;
  sun_ray.create();

  // Load shaders and sun shadow map
  shader basic_shader;
  shader shadow_shader;
  basic_shader.create_program("shaders/basic.vert", "shaders/basic.frag");
  shadow_shader.create_program("shaders/shadow.vert", "shaders/shadow.frag");
  SunShadowMap sun_shadow_map;
  sun_shadow_map.create();
  glUseProgram(basic_shader.program);
  glUniform1i(basic_shader["uSunShadowMap"], 2);

  // Load 3D models
  std::vector<std::string> car_files = {
      "3dmodels/Cars/garbage-truck.glb", "3dmodels/Cars/ambulance.glb",
      "3dmodels/Cars/police.glb",        "3dmodels/Cars/sedan.glb",
      "3dmodels/Cars/taxi.glb",          "3dmodels/Cars/suv.glb",
      "3dmodels/Cars/firetruck.glb",     "3dmodels/Cars/race.glb"};
  std::vector<GltfModel> car_models;
  car_models.reserve(car_files.size());
  for (const auto &file : car_files)
    car_models.push_back(load_gltf_model(file, 3.5f));

  GltfModel lamp_model = load_gltf_model("3dmodels/Lamps/street_lamp_01_1k.gltf", 2.5f);

  std::vector<GltfModel> trees_models;
  std::vector<std::string> tree_files = {
      "3dmodels/Nature/CommonTree_1.gltf", "3dmodels/Nature/CommonTree_2.gltf",
      "3dmodels/Nature/CommonTree_3.gltf", "3dmodels/Nature/CommonTree_4.gltf",
      "3dmodels/Nature/Pine_1.gltf",       "3dmodels/Nature/Pine_2.gltf",
      "3dmodels/Nature/Pine_3.gltf",       "3dmodels/Nature/Pine_4.gltf",
      "3dmodels/Nature/TwistedTree_1.gltf","3dmodels/Nature/TwistedTree_2.gltf"};
  std::vector<std::string> plant_files = {
      "3dmodels/Nature/Bush_Common.gltf",
      "3dmodels/Nature/Bush_Common_Flowers.gltf",
      "3dmodels/Nature/Plant_1_Big.gltf",
      "3dmodels/Nature/Plant_7_Big.gltf",
      "3dmodels/Nature/Fern_1.gltf"};
  trees_models.reserve(tree_files.size() + plant_files.size());
  for (const auto &file : tree_files)
    trees_models.push_back(load_gltf_model(file, 8.0f));
  for (const auto &file : plant_files)
    trees_models.push_back(load_gltf_model(file, 3.5f));

  GltfModel cameraman_model = load_gltf_model("3dmodels/camera-drone/source/drone.glb", 3.5f);

  // Load terrain and road textures
  texture grass_tex, asphalt_tex;
  grass_tex.load("Textures/grass_texture.jpg", 0);
  asphalt_tex.load("Textures/road.jpg", 1);

  r.start(18, 30, 0, 900);
  r.update();

  matrix_stack stack;
  int seed = rand();

  float s = 1.f / r.bbox().diagonal();
  glm::mat4 world_norm = glm::scale(glm::mat4(1.f), glm::vec3(s)) *
                         glm::translate(glm::mat4(1.f), -r.bbox().center());

  auto draw_scene = [&](shader &sh, const glm::mat4 &view, int skip_cm) {
    srand(seed);
    draw_terrain(sh, view, stack.m(), r_terrain, grass_tex);
    draw_cars(sh, view, stack, r, car_models);
    draw_cameramen(sh, view, stack, r, cameraman_model, skip_cm);
    draw_track(sh, view, stack.m(), r_track, asphalt_tex);
    draw_trees(sh, view, stack, r, trees_models);
    draw_lamps(sh, view, stack, r, lamp_model);
  };

  while (!glfwWindowShouldClose(window)) {
    auto &cam = get_camera_state();
    r.update();

    glm::mat4 sun_light_matrix = compute_sun_light_matrix(r.sunlight_direction());

    // 1. Sun shadow pass (normalized world space, without trackball)
    sun_shadow_map.begin_depth_pass();
    glUseProgram(shadow_shader.program);
    glUniformMatrix4fv(shadow_shader["uLightSpaceMatrix"], 1, GL_FALSE, &sun_light_matrix[0][0]);
    stack.load_identity();
    stack.push();
    stack.mult(world_norm);
    draw_scene(shadow_shader, glm::mat4(1.f), -1);
    stack.pop();
    sun_shadow_map.end_depth_pass(window);

    // 2. Main render pass
    glUseProgram(basic_shader.program);

    glm::vec3 sky = get_sky_color(-r.sunlight_direction().y);
    glClearColor(sky.r, sky.g, sky.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    bool is_cameraman = (cam.active_view > 0 &&
                         cam.active_view <= static_cast<int>(r.cameramen().size()));
    int active_cm = is_cameraman ? (cam.active_view - 1) : -1;

    glm::mat4 tb_mat = is_cameraman ? glm::mat4(1.f) : cam.tb.matrix();
    glm::mat4 sun_matrix_main = sun_light_matrix * glm::inverse(tb_mat);
    glm::mat4 active_view = is_cameraman
        ? cameraman_view_matrix(r.cameramen()[active_cm].frame, world_norm)
        : cam.view;

    glUniformMatrix4fv(basic_shader["uProj"], 1, GL_FALSE, &cam.proj[0][0]);
    glUniformMatrix4fv(basic_shader["uView"], 1, GL_FALSE, &active_view[0][0]);
    glUniformMatrix4fv(basic_shader["uSunLightSpaceMatrix"], 1, GL_FALSE, &sun_matrix_main[0][0]);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, sun_shadow_map.depth_texture);

    // Sun direction and intensity in View Space
    glm::vec3 sun_dir_view = glm::mat3(active_view * tb_mat) * (-r.sunlight_direction());
    float sun_intensity = glm::clamp(-r.sunlight_direction().y * 4.0f, 0.0f, 1.0f);
    glUniform3fv(basic_shader["uSunDirView"], 1, &sun_dir_view[0]);
    glUniform1f(basic_shader["uSunIntensity"], sun_intensity);

    stack.load_identity();
    stack.push();
    stack.mult(tb_mat);

    // Debug axes and sun ray (only in trackball view)
    if (!is_cameraman) {
      update_model_and_normal(basic_shader, active_view, stack.m());
      glUniform3f(basic_shader["uColor"], -1.f, 0.6f, 0.f);
      glUniform1i(basic_shader["uLightingEnabled"], 0);
      fram.bind();
      glDrawArrays(GL_LINES, 0, 6);

      glUniform3f(basic_shader["uColor"], 0.f, 0.f, 1.f);
      sun_ray.draw(r.sunlight_direction());
    }

    // Normalize world scale and center
    stack.mult(world_norm);

    // Upload lamp lights and car headlights, then draw scene
    upload_lamp_lights(basic_shader, r, lamp_model, active_view, stack.m());
    upload_headlights(basic_shader, r, active_view, stack.m());
    draw_scene(basic_shader, active_view, active_cm);

    stack.pop();
    glfwSwapBuffers(window);
    glfwPollEvents();
  }

  glUseProgram(0);
  glfwTerminate();
  return 0;
}
