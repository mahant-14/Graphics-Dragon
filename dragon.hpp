#ifndef _DRAGON_HPP_
#define _DRAGON_HPP_

#define ESCAPE 27
#define DELETE 127

#include <vector>
#include "gl_framework.hpp"
#include "shader_util.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include "glm/mat4x4.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/type_ptr.hpp"
#include "shapes.hpp"
#include "hierarchy_node.hpp"
#include "spine.hpp"
#include "wing.hpp"
#include "membrane.hpp"
#include "leg.hpp"

// attribute and uniform locations
GLuint vPosition, vColor, vNormal;
GLuint uModelViewProjectMatrix, uNormalMatrix, uShowNormals;

glm::mat4 view_matrix;
glm::mat4 projection_matrix;

// orbit camera: looks at c_target from distance c_dist (degrees for the angles)
// yaw 270 = side view with the head on the right of the screen
GLfloat c_yaw = 270.0f, c_pitch = 15.0f, c_dist = 130.0f;
glm::vec3 c_target(0.0f, 0.0f, 0.0f);

bool wireframe = false;
int win_width = 1024, win_height = 768;
bool show_normals = false;

// the spine: pelvis root + torso/neck/tail chains
drg::Spine spine;
drg::WingRig wing_rig;
drg::Membrane membrane;
bool show_membrane = true;
drg::LegRig leg_rig;

const float GROUND_Y = -18.0f;       // height of the feet; tune against the legs
drg::HNode* ground = NULL;

#endif