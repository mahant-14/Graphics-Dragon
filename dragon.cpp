#include "dragon.hpp"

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

  spine = drg::build_spine();
  wing_rig = drg::build_wings(spine.chains[drg::TORSO].joints.back());   // wings ride on the chest  
  membrane.init();
  leg_rig = drg::build_legs(spine.root);     // legs hang off the pelvis

  drg::Mesh floor_mesh;
  drg::generate_grid(400.0f, 20, glm::vec4(0.30f, 0.45f, 0.28f, 1.0f),
                                 glm::vec4(0.25f, 0.38f, 0.23f, 1.0f), floor_mesh);
  ground = new drg::HNode(NULL, "ground", floor_mesh, 0.0f, GROUND_Y, 0.0f);  
}

void renderGL(void)
{
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

  // orbit camera
  float yaw = glm::radians(c_yaw), pitch = glm::radians(c_pitch);
  glm::vec3 eye = c_target + c_dist * glm::vec3(cosf(pitch) * sinf(yaw),
                                                sinf(pitch),
                                                cosf(pitch) * cosf(yaw));
  view_matrix = glm::lookAt(eye, c_target, glm::vec3(0.0f, 1.0f, 0.0f));

  float aspect = (win_height > 0) ? (float)win_width / (float)win_height : 1.0f;
  projection_matrix = glm::perspective(glm::radians(60.0f), aspect, 0.5f, 600.0f);
  
  glUniform1i(uShowNormals, show_normals ? 1 : 0);

  ground->update_world(glm::mat4(1.0f));
  ground->render_tree();  
  
  spine.root->update_world(glm::mat4(1.0f));
  spine.root->render_tree();

  if (show_membrane)
  {
    membrane.update(spine, wing_rig);   // needs the world matrices from the line above
    membrane.render();
  }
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

  window = glfwCreateWindow(win_width, win_height, "dragon", NULL, NULL);
  if (!window)
    {
      glfwTerminate();
      return -1;
    }

  glfwMakeContextCurrent(window);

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

  while (glfwWindowShouldClose(window) == 0)
    {
      renderGL();
      glfwSwapBuffers(window);
      glfwPollEvents();
    }

  glfwTerminate();
  return 0;
}