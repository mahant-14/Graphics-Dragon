#include "gl_framework.hpp"
#include "hierarchy_node.hpp"
#include "spine.hpp"
#include "wing.hpp"

extern GLfloat c_yaw, c_pitch, c_dist;
extern bool wireframe;
extern int win_width, win_height;
extern drg::Spine spine;
extern drg::WingRig wing_rig;
extern bool show_membrane;

namespace drg
{
  //! Initialize GL State
  void initGL(void)
  {
    //Set framebuffer clear color
    glClearColor(0.10f, 0.12f, 0.16f, 1.0f);
    //Set depth buffer furthest depth
    glClearDepth(1.0);
    //Set depth test to less-than
    glDepthFunc(GL_LESS);
    //Enable depth testing
    glEnable(GL_DEPTH_TEST);
  }

  //!GLFW Error Callback
  void error_callback(int error, const char* description)
  {
    std::cerr<<description<<std::endl;
  }

  //!GLFW framebuffer resize callback
  void framebuffer_size_callback(GLFWwindow* window, int width, int height)
  {
    win_width = width;
    win_height = height;
    //!Resize the viewport to fit the window size - draw to entire window
    glViewport(0, 0, width, height);
  }

  //!GLFW keyboard callback
  void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods)
  {
    if (action != GLFW_PRESS && action != GLFW_REPEAT)
      return;

    //!Close the window if the ESC key was pressed
    if (key == GLFW_KEY_ESCAPE)
      {
        glfwSetWindowShouldClose(window, GL_TRUE);
        return;
      }

    // ---- view ----
    if (key == GLFW_KEY_TAB && action == GLFW_PRESS) { wireframe = !wireframe; return; }
    if (key == GLFW_KEY_M && action == GLFW_PRESS) { show_membrane = !show_membrane; return; }

    // orbit camera
    if (key == GLFW_KEY_LEFT_BRACKET)  { c_yaw   -= 3.0f; return; }
    if (key == GLFW_KEY_RIGHT_BRACKET) { c_yaw   += 3.0f; return; }
    if (key == GLFW_KEY_MINUS)         { c_pitch -= 3.0f; if (c_pitch < -89.0f) c_pitch = -89.0f; return; }
    if (key == GLFW_KEY_EQUAL)         { c_pitch += 3.0f; if (c_pitch >  89.0f) c_pitch =  89.0f; return; }
    if (key == GLFW_KEY_Z)             { c_dist /= 1.1f;  if (c_dist <   3.0f) c_dist =   3.0f; return; }
    if (key == GLFW_KEY_X)             { c_dist *= 1.1f;  if (c_dist > 400.0f) c_dist = 400.0f; return; }

    // ---- spine posing ----
    // 1-4 pick a spine chain (the enum order torso/neck/tail/head matches the key order),
    // 5-9 pick a wing part (arm, finger 1-4); W cycles both / +X only / -X only wing.
    if (key >= GLFW_KEY_1 && key <= GLFW_KEY_4) { wing_rig.active = false; spine.select_chain(key - GLFW_KEY_1); return; }
    if (key >= GLFW_KEY_5 && key <= GLFW_KEY_9) { wing_rig.select_part(key - GLFW_KEY_5); return; }
    if (key == GLFW_KEY_W) { wing_rig.cycle_sides(); return; }
    if (key == GLFW_KEY_COMMA)  { if (wing_rig.active) wing_rig.select_joint(-1); else spine.select_joint(-1); return; }
    if (key == GLFW_KEY_PERIOD) { if (wing_rig.active) wing_rig.select_joint(+1); else spine.select_joint(+1); return; }

    drg::Scope scope = (mods & GLFW_MOD_CONTROL) ? drg::WHOLE_SPINE
                     : (mods & GLFW_MOD_SHIFT)   ? drg::WHOLE_CHAIN
                                                 : drg::ONE_JOINT;
    const float STEP = 3.0f;
    // for the wings: UP/DOWN = flap up/down, LEFT/RIGHT = sweep back/forward
    auto bend = [&](float p, float y)
      { if (wing_rig.active) wing_rig.bend(p, y, scope); else spine.bend(p, y, scope); };
    if (key == GLFW_KEY_UP)    { bend(-STEP, 0.0f); return; }
    if (key == GLFW_KEY_DOWN)  { bend( STEP, 0.0f); return; }
    if (key == GLFW_KEY_LEFT)  { bend(0.0f,  STEP); return; }
    if (key == GLFW_KEY_RIGHT) { bend(0.0f, -STEP); return; }
    if (key == GLFW_KEY_SPACE) { spine.reset(); wing_rig.reset(); return; }
  }
};