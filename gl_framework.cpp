#include "gl_framework.hpp"
#include "hierarchy_node.hpp"
#include "spine.hpp"
#include "wing.hpp"
#include "leg.hpp"
#include "keyframes.hpp"

extern bool idle_on;

extern GLfloat c_yaw, c_pitch, c_dist;
extern bool wireframe;
extern int win_width, win_height;
extern drg::Spine spine;
extern drg::WingRig wing_rig;
extern bool show_membrane;
extern drg::LegRig leg_rig;
extern bool show_normals;
extern bool follow_cam, cam_snap;
extern GLfloat f_yaw, f_pitch, f_dist;
extern glm::vec3 dragon_pos;
extern float dragon_heading;
extern bool fill_on;
extern bool bump_on;
extern bool show_skin, show_cones;
extern bool flap_on;
extern float mood_target;
extern float palette_target;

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
    glEnable(GL_MULTISAMPLE);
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

    // while playing or recording, ignore everything except Esc (above) and P
    if (keyframe_active() && key != GLFW_KEY_P) return;

    // ---- view ----
    if (key == GLFW_KEY_TAB && action == GLFW_PRESS) { wireframe = !wireframe; return; }
    if (key == GLFW_KEY_M && action == GLFW_PRESS) { show_membrane = !show_membrane; return; }
    if (key == GLFW_KEY_N && action == GLFW_PRESS) { show_normals = !show_normals; return; }
    if (key == GLFW_KEY_C && action == GLFW_PRESS) { follow_cam = !follow_cam; cam_snap = true; return; }
    if (key == GLFW_KEY_F && action == GLFW_PRESS) { fill_on = !fill_on; return; }
    if (key == GLFW_KEY_B && action == GLFW_PRESS) { bump_on = !bump_on; return; }
    if (key == GLFW_KEY_G && action == GLFW_PRESS) { show_skin = !show_skin; return; }
    if (key == GLFW_KEY_H && action == GLFW_PRESS) { show_cones = !show_cones; return; }    
    if (key == GLFW_KEY_T && action == GLFW_PRESS) { idle_on = !idle_on; return; }
    if (key == GLFW_KEY_V && action == GLFW_PRESS) { flap_on = !flap_on; return; }  

    if (key == GLFW_KEY_S && action == GLFW_PRESS) { keyframe_save();         return; }
    if (key == GLFW_KEY_L && action == GLFW_PRESS) { keyframe_load();         return; }
    if (key == GLFW_KEY_P && action == GLFW_PRESS) { keyframe_play();   return; }
    if (key == GLFW_KEY_R && action == GLFW_PRESS) { keyframe_record(); return; }
    if (key == GLFW_KEY_Y && action == GLFW_PRESS) { keyframe_toggle_smooth(); return; }
    if (key == GLFW_KEY_E && action == GLFW_PRESS) { keyframe_toggle_auto_flight(); return; }

    // orbit / follow camera: the same keys act on whichever is active
    GLfloat& yaw   = follow_cam ? f_yaw   : c_yaw;
    GLfloat& pitch = follow_cam ? f_pitch : c_pitch;
    GLfloat& dist  = follow_cam ? f_dist  : c_dist;
    if (key == GLFW_KEY_LEFT_BRACKET)  { yaw   -= 3.0f; return; }
    if (key == GLFW_KEY_RIGHT_BRACKET) { yaw   += 3.0f; return; }
    if (key == GLFW_KEY_MINUS)         { pitch -= 3.0f; if (pitch < -89.0f) pitch = -89.0f; return; }
    if (key == GLFW_KEY_EQUAL)         { pitch += 3.0f; if (pitch >  89.0f) pitch =  89.0f; return; }
    if (key == GLFW_KEY_Z)             { dist /= 1.1f;  if (dist <   3.0f) dist =   3.0f; return; }
    if (key == GLFW_KEY_X)             { dist *= 1.1f;  if (dist > 400.0f) dist = 400.0f; return; }

    // 1-4 spine chain, 5-9 wing part, 0 legs. W cycles both / +X only / -X only for
    // whichever of legs or wings is selected. , and . pick the joint inside the selection.
    if (key >= GLFW_KEY_1 && key <= GLFW_KEY_4) { wing_rig.active = leg_rig.active = false; spine.select_chain(key - GLFW_KEY_1); return; }
    if (key >= GLFW_KEY_5 && key <= GLFW_KEY_9) { leg_rig.active = false; wing_rig.select_part(key - GLFW_KEY_5); return; }
    if (key == GLFW_KEY_0) { wing_rig.active = false; leg_rig.select((mods & GLFW_MOD_SHIFT) ? 1 : 0); return; }
    if (key == GLFW_KEY_W) { if (leg_rig.active) leg_rig.cycle_sides(); else wing_rig.cycle_sides(); return; }
    if (key == GLFW_KEY_COMMA || key == GLFW_KEY_PERIOD)
      {
        int step = (key == GLFW_KEY_COMMA) ? -1 : +1;
        if (leg_rig.active)       leg_rig.select_joint(step);
        else if (wing_rig.active) wing_rig.select_joint(step);
        else                      spine.select_joint(step);
        return;
      }
    if (key == GLFW_KEY_D && action == GLFW_PRESS) { mood_target = (mood_target < 0.5f) ? 1.0f : 0.0f; return; }
    if (key == GLFW_KEY_A && action == GLFW_PRESS) { palette_target = (palette_target < 0.5f) ? 1.0f : 0.0f;
                                                      std::cout << "Palette: " << (palette_target < 0.5f ? "ember" : "azure") << std::endl; return; }

    drg::Scope scope = (mods & GLFW_MOD_CONTROL) ? drg::WHOLE_SPINE
                     : (mods & GLFW_MOD_SHIFT)   ? drg::WHOLE_CHAIN
                                                 : drg::ONE_JOINT;
    const float STEP = 3.0f;
    // jaw: J opens, Shift+J closes (limits 0..40 are enforced by the node)
    if (key == GLFW_KEY_J) { spine.open_jaw((mods & GLFW_MOD_SHIFT) ? -STEP : STEP); return; }
    
    // for the wings: UP/DOWN = flap up/down, LEFT/RIGHT = sweep back/forward
    auto bend = [&](float p, float y)
      {
        if (leg_rig.active)       leg_rig.bend(p, y, scope);
        else if (wing_rig.active) wing_rig.bend(p, y, scope);
        else                      spine.bend(p, y, scope);
      };

    if (key == GLFW_KEY_UP)    { bend(-STEP, 0.0f); return; }
    if (key == GLFW_KEY_DOWN)  { bend( STEP, 0.0f); return; }
    if (key == GLFW_KEY_LEFT)  { bend(0.0f,  STEP); return; }
    if (key == GLFW_KEY_RIGHT) { bend(0.0f, -STEP); return; }
    if (key == GLFW_KEY_SPACE) { spine.reset(); wing_rig.reset(); leg_rig.reset();
                                dragon_pos = glm::vec3(0.0f); dragon_heading = 0.0f; cam_snap = true; return; }
  }
};