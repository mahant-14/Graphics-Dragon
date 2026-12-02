#ifndef _HNODE_HPP_
#define _HNODE_HPP_

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <vector>
#include <string>
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include "glm/mat4x4.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/type_ptr.hpp"

#include "gl_framework.hpp"
#include "shapes.hpp"

namespace drg
{
  //! One body part. The mesh hangs off the node's origin (the joint); the node
  //! is placed at (tx, ty, tz) in its parent's frame and then rotated about that joint.
  class HNode
  {
    GLfloat tx, ty, tz;
    GLfloat init_tx, init_ty, init_tz;
    GLfloat rx, ry, rz;
    GLfloat rx_min, rx_max;
    GLfloat ry_min, ry_max;
    GLfloat rz_min, rz_max;

    GLuint num_vertices;
    GLuint vao, vbo;
    GLuint texture_id;   // 0 = untextured

    glm::mat4 rotation;
    glm::mat4 translation;
    glm::mat4 rest;             // constant orientation applied before the joint rotation
    glm::mat4 world_matrix;     // model matrix of this node, refreshed by update_world()

    std::vector<HNode*> children;
    HNode* parent;
    std::string name;

    void update_matrices();

  public:
    HNode(HNode* a_parent, const std::string& a_name, const Mesh& a_mesh,
          GLfloat atx, GLfloat aty, GLfloat atz, GLuint a_texture = 0);

    void set_rotation_limits(GLfloat rxmin, GLfloat rxmax,
                             GLfloat rymin, GLfloat rymax,
                             GLfloat rzmin, GLfloat rzmax);

    //! Orientation of the node frame at joint angle 0 (e.g. which way the bone points)
    void set_rest(const glm::mat4& r) { rest = r; }
    void set_texture(GLuint t) { texture_id = t; }

    void add_child(HNode*);

    //! Recompute world matrices of this node and all its descendants
    void update_world(const glm::mat4& parent_world);
    //! Draw this node only (uses world_matrix)
    void render();
    //! Draw this node and all its descendants
    void render_tree();
    void reset();

    void inc_rx(GLfloat step = 3.0f);
    void dec_rx(GLfloat step = 3.0f);
    void inc_ry(GLfloat step = 3.0f);
    void dec_ry(GLfloat step = 3.0f);
    void inc_rz(GLfloat step = 3.0f);
    void dec_rz(GLfloat step = 3.0f);
    
    //! Absolute joint angles in degrees, clamped to the limits
    void set_rotation(GLfloat x, GLfloat y, GLfloat z);

    GLfloat get_rx() const { return rx; }
    GLfloat get_ry() const { return ry; }
    GLfloat get_rz() const { return rz; }

    const glm::mat4& get_world_matrix() const { return world_matrix; }
    const std::string& get_name() const { return name; }
  };
}

#endif