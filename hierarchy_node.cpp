#include "hierarchy_node.hpp"
#include "glm/glm.hpp"
#include <algorithm>

extern GLuint vPosition, vColor, vNormal, uModelViewProjectMatrix, uNormalMatrix, uModelMatrix;
extern glm::mat4 view_matrix, projection_matrix;

namespace drg
{
  HNode::HNode(HNode* a_parent, const std::string& a_name,
               const Mesh& a_mesh,
               GLfloat atx, GLfloat aty, GLfloat atz)
  {
    name = a_name;
    num_vertices = (GLuint)a_mesh.size();

    std::size_t pos_size = a_mesh.positions.size() * sizeof(glm::vec4);
    std::size_t col_size = a_mesh.colors.size()    * sizeof(glm::vec4);
    std::size_t nrm_size = a_mesh.normals.size() * sizeof(glm::vec4);

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);

    // buffer layout: [positions | colors | normals]
    glBufferData(GL_ARRAY_BUFFER, pos_size + col_size + nrm_size, NULL, GL_STATIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, pos_size, a_mesh.positions.data());
    glBufferSubData(GL_ARRAY_BUFFER, pos_size, col_size, a_mesh.colors.data());
    glBufferSubData(GL_ARRAY_BUFFER, pos_size + col_size, nrm_size, a_mesh.normals.data());

    glEnableVertexAttribArray(vPosition);
    glVertexAttribPointer(vPosition, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(0));

    glEnableVertexAttribArray(vColor);
    glVertexAttribPointer(vColor, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(pos_size));

    glEnableVertexAttribArray(vNormal);
    glVertexAttribPointer(vNormal, 4, GL_FLOAT, GL_FALSE, 0, BUFFER_OFFSET(pos_size + col_size));

    if (a_parent == NULL)
      parent = NULL;
    else
      {
        parent = a_parent;
        parent->add_child(this);
      }

    tx = atx; ty = aty; tz = atz;
    init_tx = atx; init_ty = aty; init_tz = atz;
    rx = ry = rz = 0.0f;

    rx_min = ry_min = rz_min = -360.0f;
    rx_max = ry_max = rz_max =  360.0f;

    world_matrix = glm::mat4(1.0f);
    rest = glm::mat4(1.0f);
    update_matrices();
  }

  void HNode::set_rotation_limits(GLfloat rxmin, GLfloat rxmax,
                                  GLfloat rymin, GLfloat rymax,
                                  GLfloat rzmin, GLfloat rzmax)
  {
    rx_min = rxmin; rx_max = rxmax;
    ry_min = rymin; ry_max = rymax;
    rz_min = rzmin; rz_max = rzmax;
  }

  void HNode::update_matrices()
  {
    rotation = glm::rotate(glm::mat4(1.0f), glm::radians(rx), glm::vec3(1.0f, 0.0f, 0.0f));
    rotation = glm::rotate(rotation, glm::radians(ry), glm::vec3(0.0f, 1.0f, 0.0f));
    rotation = glm::rotate(rotation, glm::radians(rz), glm::vec3(0.0f, 0.0f, 1.0f));

    translation = glm::translate(glm::mat4(1.0f), glm::vec3(tx, ty, tz));
  }

  void HNode::add_child(HNode* a_child)
  {
    children.push_back(a_child);
  }

  void HNode::update_world(const glm::mat4& parent_world)
  {
    world_matrix = parent_world * translation * rest * rotation;
    for (size_t i = 0; i < children.size(); ++i)
      children[i]->update_world(world_matrix);
  }

  void HNode::render()
  {
    glm::mat4 mvp = projection_matrix * view_matrix * world_matrix;
    glUniformMatrix4fv(uModelViewProjectMatrix, 1, GL_FALSE, glm::value_ptr(mvp));

    // world matrices are rigid (no scale), so the normal matrix is just their 3x3 part
    glm::mat3 nm = glm::mat3(world_matrix);
    glUniformMatrix3fv(uNormalMatrix, 1, GL_FALSE, glm::value_ptr(nm));
    glUniformMatrix4fv(uModelMatrix, 1, GL_FALSE, glm::value_ptr(world_matrix));
    
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, num_vertices);
  }

  void HNode::render_tree()
  {
    render();
    for (size_t i = 0; i < children.size(); ++i)
      children[i]->render_tree();
  }

  void HNode::reset()
  {
    tx = init_tx, ty = init_ty, tz = init_tz;
    rx = ry = rz = 0.0f;
    update_matrices();
  }

  void HNode::inc_rx(GLfloat step) { rx = std::min(rx + step, rx_max); update_matrices(); }
  void HNode::dec_rx(GLfloat step) { rx = std::max(rx - step, rx_min); update_matrices(); }
  void HNode::inc_ry(GLfloat step) { ry = std::min(ry + step, ry_max); update_matrices(); }
  void HNode::dec_ry(GLfloat step) { ry = std::max(ry - step, ry_min); update_matrices(); }
  void HNode::inc_rz(GLfloat step) { rz = std::min(rz + step, rz_max); update_matrices(); }
  void HNode::dec_rz(GLfloat step) { rz = std::max(rz - step, rz_min); update_matrices(); }
}