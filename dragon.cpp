#include "dragon.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include "textures.hpp"
#include "body.hpp"
#include "anim.hpp"
#include "keyframes.hpp"
#include <cstring>

GLuint shaderProgram;

void initBuffersGL(void)
{
  std::string vertex_shader_file("vshader.glsl");
  std::string fragment_shader_file("fshader.glsl");

  std::vector<GLuint> shaderList;
  shaderList.push_back(drg::LoadShaderGL(GL_VERTEX_SHADER, vertex_shader_file));
  shaderList.push_back(drg::LoadShaderGL(GL_FRAGMENT_SHADER, fragment_shader_file));

  shaderProgram = drg::CreateProgramGL(shaderList);
  glUseProgram(shaderProgram);

  vPosition = glGetAttribLocation(shaderProgram, "vPosition");
  vColor = glGetAttribLocation(shaderProgram, "vColor");
  vNormal = glGetAttribLocation(shaderProgram, "vNormal");
  uModelViewProjectMatrix = glGetUniformLocation(shaderProgram, "uModelViewProjectMatrix");
  uNormalMatrix = glGetUniformLocation(shaderProgram, "uNormalMatrix");
  uShowNormals = glGetUniformLocation(shaderProgram, "uShowNormals");
  uFogColor = glGetUniformLocation(shaderProgram, "uFogColor");

  uKeyDir = glGetUniformLocation(shaderProgram, "uKeyDir");
  uKeyColor = glGetUniformLocation(shaderProgram, "uKeyColor");
  uFillDir = glGetUniformLocation(shaderProgram, "uFillDir");
  uFillColor = glGetUniformLocation(shaderProgram, "uFillColor");
  uSkyAmbient = glGetUniformLocation(shaderProgram, "uSkyAmbient");
  uGroundAmbient = glGetUniformLocation(shaderProgram, "uGroundAmbient");
  uModelMatrix = glGetUniformLocation(shaderProgram, "uModelMatrix");
  uEyePos = glGetUniformLocation(shaderProgram, "uEyePos");
  uSpecular = glGetUniformLocation(shaderProgram, "uSpecular");  

  texCoord = glGetAttribLocation(shaderProgram, "texCoord");
  uUseTexture = glGetUniformLocation(shaderProgram, "uUseTexture");
  uTexture = glGetUniformLocation(shaderProgram, "uTexture");
  uBumpScale = glGetUniformLocation(shaderProgram, "uBumpScale");

  glUniform1i(uTexture, 0);       // sampler reads texture unit 0
  drg::init_textures();           // before build_spine, which attaches tex_test

  vBoneIdx = glGetAttribLocation(shaderProgram, "vBoneIdx");
  vBoneWgt = glGetAttribLocation(shaderProgram, "vBoneWgt");
  uSkinned = glGetUniformLocation(shaderProgram, "uSkinned");
  uTriplanar = glGetUniformLocation(shaderProgram, "uTriplanar");  
  uTranslucency = glGetUniformLocation(shaderProgram, "uTranslucency");

  uFirePos = glGetUniformLocation(shaderProgram, "uFirePos");
  uFireColor = glGetUniformLocation(shaderProgram, "uFireColor");
  uFireRange = glGetUniformLocation(shaderProgram, "uFireRange");

  uBodyStop = glGetUniformLocation(shaderProgram, "uBodyStop");
  uPale = glGetUniformLocation(shaderProgram, "uPale");
  uRim = glGetUniformLocation(shaderProgram, "uRim");  

  uBone = glGetUniformLocation(shaderProgram, "uBone");
  uTint = glGetUniformLocation(shaderProgram, "uTint");
  uEyeBlue = glGetUniformLocation(shaderProgram, "uEyeBlue");

  uSunDir = glGetUniformLocation(shaderProgram, "uSunDir");
  uSunGlow = glGetUniformLocation(shaderProgram, "uSunGlow");

  spine = drg::build_spine();
  wing_rig = drg::build_wings(spine.chains[drg::TORSO].joints.back());   // wings ride on the chest  
  membrane.init();
  leg_rig = drg::build_legs(spine.root, four_legs ? spine.chains[drg::TORSO].joints.back() : NULL);

  drg::Mesh floor_mesh;
  drg::generate_grid(800.0f, 40, glm::vec4(1.0f), glm::vec4(0.83f, 0.83f, 0.83f, 1.0f), floor_mesh);
  ground = new drg::HNode(NULL, "ground", floor_mesh, 0.0f, GROUND_Y, 0.0f);  

  spine.root->update_world(glm::mat4(1.0f));   // rest pose: Skin::init captures the inverse bind matrices
  skin.init(spine, leg_rig, wing_rig); 
  fire.init();
  sky.init();
}

void update_motion(GLFWwindow* w, float dt)
{
  float move = (glfwGetKey(w, GLFW_KEY_I) == GLFW_PRESS ? 1.0f : 0.0f)
             - (glfwGetKey(w, GLFW_KEY_K) == GLFW_PRESS ? 1.0f : 0.0f);
  float turn = (glfwGetKey(w, GLFW_KEY_U) == GLFW_PRESS ? 1.0f : 0.0f)
             - (glfwGetKey(w, GLFW_KEY_O) == GLFW_PRESS ? 1.0f : 0.0f);

  dragon_heading += turn * TURN_SPEED * dt;
  float h = glm::radians(dragon_heading);
  dragon_pos += glm::vec3(sinf(h), 0.0f, cosf(h)) * (move * MOVE_SPEED * dt);
}

void update_mood(float dt)
{
  float step = MOOD_RATE * dt;
  if (mood < mood_target)      mood = std::min(mood + step, mood_target);
  else if (mood > mood_target) mood = std::max(mood - step, mood_target);

  key_color      = glm::mix(MOOD_DAY.key,        MOOD_DUSK.key,        mood);
  sky_ambient    = glm::mix(MOOD_DAY.sky_amb,    MOOD_DUSK.sky_amb,    mood);
  ground_ambient = glm::mix(MOOD_DAY.ground_amb, MOOD_DUSK.ground_amb, mood);
}

void update_palette(float dt)
{
  float step = PALETTE_RATE * dt;
  if (palette_blend < palette_target)      palette_blend = std::min(palette_blend + step, palette_target);
  else if (palette_blend > palette_target) palette_blend = std::max(palette_blend - step, palette_target);

  for (int i = 0; i < 5; ++i)
    palette.stop[i] = glm::mix(PALETTE_EMBER.stop[i], PALETTE_AZURE.stop[i], palette_blend);
  palette.pale = glm::mix(PALETTE_EMBER.pale, PALETTE_AZURE.pale, palette_blend);
  palette.rim  = glm::mix(PALETTE_EMBER.rim,  PALETTE_AZURE.rim,  palette_blend);
  palette.membrane_a = glm::mix(PALETTE_EMBER.membrane_a, PALETTE_AZURE.membrane_a, palette_blend);
  palette.membrane_b = glm::mix(PALETTE_EMBER.membrane_b, PALETTE_AZURE.membrane_b, palette_blend);
  palette.bone       = glm::mix(PALETTE_EMBER.bone,       PALETTE_AZURE.bone,       palette_blend);
  palette.ground     = glm::mix(PALETTE_EMBER.ground,     PALETTE_AZURE.ground,     palette_blend);
  palette.eye_blue   = glm::mix(PALETTE_EMBER.eye_blue,   PALETTE_AZURE.eye_blue,   palette_blend);

  for (int i = 0; i < 2; ++i)
    {
      palette.horizon[i] = glm::mix(PALETTE_EMBER.horizon[i], PALETTE_AZURE.horizon[i], palette_blend);
      palette.zenith[i]  = glm::mix(PALETTE_EMBER.zenith[i],  PALETTE_AZURE.zenith[i],  palette_blend);
    }
  palette.glow = glm::mix(PALETTE_EMBER.glow, PALETTE_AZURE.glow, palette_blend);

  sky_horizon = glm::mix(palette.horizon[0], palette.horizon[1], mood);   // mood is current: update_mood runs first
  sky_zenith  = glm::mix(palette.zenith[0],  palette.zenith[1],  mood);
  SKY_COLOR   = sky_horizon;                                              // clear colour and fog colour
}

void renderGL(void)
{
  drg::keyframe_update(glfwGetTime());     // playback / recording writes the pose, camera and position first
  update_mood(0.0f);                       // recompute the lighting and sky colours from a keyed mood / palette this frame
  update_palette(0.0f);                    // (a step of 0 only refreshes the derived colours, it does not move anything)
  
  glClearColor(SKY_COLOR.r, SKY_COLOR.g, SKY_COLOR.b, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glUniform3fv(uFogColor, 1, glm::value_ptr(SKY_COLOR));
  glUniform3fv(uKeyDir, 1, glm::value_ptr(key_dir));
  glUniform3fv(uKeyColor, 1, glm::value_ptr(key_color));
  glUniform3fv(uFillDir, 1, glm::value_ptr(fill_dir));
  glm::vec3 fc = fill_on ? fill_color : glm::vec3(0.0f);
  glUniform3fv(uFillColor, 1, glm::value_ptr(fc));
  glUniform3fv(uSkyAmbient, 1, glm::value_ptr(sky_ambient));
  glUniform3fv(uGroundAmbient, 1, glm::value_ptr(ground_ambient));
  glUniform3fv(uBodyStop, 5, glm::value_ptr(palette.stop[0]));   // vec3s are tightly packed: 5 stops = 15 floats
  glUniform3fv(uPale, 1, glm::value_ptr(palette.pale));
  glUniform3fv(uRim, 1, glm::value_ptr(palette.rim));
  glUniform3fv(uBone, 1, glm::value_ptr(palette.bone));
  glUniform3f(uTint, 1.0f, 1.0f, 1.0f);                           // must be set every frame: an unset vec3 reads as 0
  glUniform1f(uEyeBlue, 0.0f);
  glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

  // ---- camera ----
  glm::vec3 eye, target;
  if (follow_cam)
    {
      float h = glm::radians(dragon_heading);
      target = dragon_pos + glm::vec3(sinf(h), 0.0f, cosf(h)) * LOOK_AHEAD;

      float yaw = glm::radians(dragon_heading + 180.0f + f_yaw), pitch = glm::radians(f_pitch);
      glm::vec3 want = target + f_dist * glm::vec3(cosf(pitch) * sinf(yaw),
                                                   sinf(pitch),
                                                   cosf(pitch) * cosf(yaw));
      if (cam_snap) { cam_eye = want; cam_snap = false; }
      else cam_eye += (want - cam_eye) * (1.0f - expf(-FOLLOW_RATE * frame_dt));
      eye = cam_eye;
    }
  else
    {
      float yaw = glm::radians(c_yaw), pitch = glm::radians(c_pitch);
      target = c_target;
      eye = c_target + c_dist * glm::vec3(cosf(pitch) * sinf(yaw),
                                          sinf(pitch),
                                          cosf(pitch) * cosf(yaw));
    }
  view_matrix = glm::lookAt(eye, target, glm::vec3(0.0f, 1.0f, 0.0f));
  glUniform3fv(uEyePos, 1, glm::value_ptr(eye));

  float aspect = (win_height > 0) ? (float)win_width / (float)win_height : 1.0f;
  projection_matrix = glm::perspective(glm::radians(60.0f), aspect, 0.5f, 600.0f);

  glUniform1i(uShowNormals, show_normals ? 1 : 0);
  glm::vec3 sun_glow = palette.glow * glm::mix(0.6f, 1.0f, mood);
  glUniform3fv(uSunDir, 1, glm::value_ptr(drg::SKY_SUN_DIR));
  glUniform3fv(uSunGlow, 1, glm::value_ptr(sun_glow));
  if (!wireframe)
    sky.render(view_matrix, projection_matrix, eye, sky_horizon, sky_zenith, palette.glow, glm::mix(0.6f, 1.0f, mood));

  // ---- pose (must come before anything is drawn: the flame light uniforms depend on it) ----
  if (idle_on && !drg::keyframe_active()) drg::apply_idle(spine, anim_time);

  if (flap_on)
    {
      bool kf = drg::keyframe_active();
      float phase = 0.0f, amp = 1.0f;
      if (kf) drg::keyframe_flap_state(phase, amp);
      else    phase = drg::free_flap_phase(anim_time);
      drg::apply_flap(wing_rig, phase, amp, kf);       // additive on top of keyed poses
    }

  // the jaw opens with the breath for this frame only (restored at the end), so keyed or hand-set jaw angles are not disturbed
  drg::HNode* jaw = spine.jaw;
  const float jaw_base = jaw->get_rx();
  jaw->set_rotation(std::max(jaw_base, JAW_OPEN_BREATH * glm::clamp(2.0f * breath, 0.0f, 1.0f)),
                    jaw->get_ry(), jaw->get_rz());

  glm::mat4 dragon_world = glm::translate(glm::mat4(1.0f), dragon_pos)
                         * glm::rotate(glm::mat4(1.0f), glm::radians(dragon_heading), glm::vec3(0.0f, 1.0f, 0.0f))
                         * glm::rotate(glm::mat4(1.0f), glm::radians(dragon_pitch),   glm::vec3(1.0f, 0.0f, 0.0f))
                         * glm::rotate(glm::mat4(1.0f), glm::radians(dragon_roll),    glm::vec3(0.0f, 0.0f, 1.0f));
  spine.root->update_world(dragon_world);

  // fire emitter and flame light (need the world matrices from the line above)
  {
    const glm::mat4& H = spine.chains[drg::HEAD].joints[0]->get_world_matrix();
    const glm::mat4& J = spine.jaw->get_world_matrix();
    glm::vec3 upper = glm::vec3(H * glm::vec4(LIP_UPPER, 1.0f));
    glm::vec3 lower = glm::vec3(J * glm::vec4(JAW_TIP, 1.0f));
    glm::vec3 jet = glm::normalize(glm::vec3(H * glm::vec4(0.0f, -0.05f, 1.0f, 0.0f)));
    glm::vec3 mouth = 0.5f * (upper + lower) + jet * 1.0f;
    float intensity = glm::clamp((breath - 0.2f) / 0.8f, 0.0f, 1.0f);
    fire.update(frame_dt, intensity, mouth, jet);

    // flame light: warm, flickering, fades with the fire
    float t = fire_clock;
    float flicker = 1.0f + 0.18f * sinf(37.0f * t) + 0.12f * sinf(23.0f * t + 1.3f) + 0.08f * sinf(61.0f * t + 0.4f);
    glm::vec3 fire_col = glm::vec3(1.0f, 0.55f, 0.20f) * (FIRE_LIGHT_GAIN * intensity * flicker);
    glm::vec3 fire_pos = mouth + jet * FIRE_LIGHT_AHEAD;
    glUniform3fv(uFirePos, 1, glm::value_ptr(fire_pos));
    glUniform3fv(uFireColor, 1, glm::value_ptr(fire_col));
    glUniform1f(uFireRange, FIRE_LIGHT_RANGE);
  }

  // ---- ground ----
  const float PATTERN = 40.0f;      // checker period: 2 tiles
  glm::vec3 snap(floorf(dragon_pos.x / PATTERN) * PATTERN, 0.0f,
                 floorf(dragon_pos.z / PATTERN) * PATTERN);

  glUniform1f(uSpecular, 0.0f);        // matte ground
  ground->update_world(glm::translate(glm::mat4(1.0f), snap));
  glUniform3fv(uTint, 1, glm::value_ptr(palette.ground));
  ground->render_tree();
  glUniform3f(uTint, 1.0f, 1.0f, 1.0f);

  // ---- dragon ----
  glUniform1f(uSpecular, 0.3f);        // slightly glossy scales
  glUniform1f(uBumpScale, bump_on ? BUMP_SCALE : 0.0f);
  if (show_cones) spine.root->render_tree();
  if (show_skin)
    {
      skin.render();
      glUniform1f(uEyeBlue, palette.eye_blue);
      for (int s = 0; s < 2; ++s) spine.eyes[s]->render();
      glUniform1f(uEyeBlue, 0.0f);
    }

  if (show_membrane)
    {
      glUniform1f(uSpecular, 0.0f);      // matte skin
      membrane.update(spine, wing_rig, leg_rig, glm::vec4(palette.membrane_a, 1.0f), glm::vec4(palette.membrane_b, 1.0f));  
      membrane.render();
    }

  // ---- fire: additive billboards, drawn last so the opaque scene is already in the depth buffer ----
  fire.render(view_matrix, projection_matrix, sky_ambient + 0.5f * key_color);  

  jaw->set_rotation(jaw_base, jaw->get_ry(), jaw->get_rz());      // undo the breath opening
}

int main(int argc, char** argv)
{
  GLFWwindow* window;

  glfwSetErrorCallback(drg::error_callback);

  if (!glfwInit())
    return -1;

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

  int arg = 1;                                       // ./dragon [wyvern|dragon] [W H]
  if (arg < argc && std::strcmp(argv[arg], "dragon") == 0) { four_legs = true; ++arg; }
  else if (arg < argc && std::strcmp(argv[arg], "wyvern") == 0) ++arg;
  if (arg + 1 < argc) { win_width = atoi(argv[arg]); win_height = atoi(argv[arg + 1]); }
  std::cout << (four_legs ? "Dragon: four legs" : "Wyvern: two legs") << std::endl;
  glfwWindowHint(GLFW_SAMPLES, 4);
  
  window = glfwCreateWindow(win_width, win_height, "dragon", NULL, NULL);
  if (!window)
    {
      glfwTerminate();
      return -1;
    }

  glfwMakeContextCurrent(window);
  glfwSwapInterval(1);                  // vsync: one swap per display refresh

  glewExperimental = GL_TRUE;
  GLenum err = glewInit();
  if (GLEW_OK != err)
    std::cerr << "GLEW Init Failed" << std::endl;

  std::cout << "Vendor: "   << glGetString(GL_VENDOR)   << std::endl;
  std::cout << "Renderer: " << glGetString(GL_RENDERER) << std::endl;
  std::cout << "Version: "  << glGetString(GL_VERSION)  << std::endl;
  std::cout << "GLSL Version: " << glGetString(GL_SHADING_LANGUAGE_VERSION) << std::endl;

  glfwSetKeyCallback(window, drg::key_callback);
  glfwSetFramebufferSizeCallback(window, drg::framebuffer_size_callback);
  glfwSetInputMode(window, GLFW_STICKY_KEYS, GL_TRUE);

  // the framebuffer can be larger than the window on HiDPI screens
  glfwGetFramebufferSize(window, &win_width, &win_height);
  glViewport(0, 0, win_width, win_height);

  drg::initGL();
  initBuffersGL();

  double last_time = glfwGetTime();
  while (glfwWindowShouldClose(window) == 0)
    {
      double now = glfwGetTime();
      frame_dt = drg::keyframe_recording() ? 1.0f / drg::RECORD_FPS
                                           : std::min((float)(now - last_time), 0.1f);
      update_mood(frame_dt);
      update_palette(frame_dt);
      last_time = now;
      if (idle_on || flap_on) anim_time += frame_dt;

      if (!drg::keyframe_active()) update_motion(window, frame_dt);   // held keys must not move the dragon during playback
      static bool was_active = false;
      bool active = drg::keyframe_active();
      if (active && !was_active) { fire.clear(); fire_clock = 0.0f; }   // a fresh start when an animation begins
      was_active = active;
      fire_clock += frame_dt;
      if (!active)
        {
          float target = (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) ? 1.0f : 0.0f;
          float rate = (target > breath) ? BREATH_ATTACK : BREATH_RELEASE;
          float step = rate * frame_dt;
          breath = (breath < target) ? std::min(breath + step, target) : std::max(breath - step, target);
        }
      renderGL();
      drg::keyframe_after_render();                                   // before the swap: reads the back buffer
      glfwSwapBuffers(window);
      glfwPollEvents();
    }

  glfwTerminate();
  return 0;
}