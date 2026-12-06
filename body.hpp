#ifndef _BODY_HPP_
#define _BODY_HPP_

#include <vector>
#include "shapes.hpp"
#include "spine.hpp"
#include "leg.hpp"
#include "wing.hpp"

namespace drg
{
  const int MAX_BONES = 64;      // must match uBones[] in vshader.glsl

  //! Smooth skin of the body in the REST pose, in the pelvis frame (+Z toward the head).
  //! Built from a signed distance field and extracted with naive surface nets.
  //! cell = grid spacing in world units (smaller = finer and slower to build).
  Mesh build_body_mesh(float cell = 0.3f, bool fore = false);

  //! Lower jaw in the rest pose (pelvis frame); a separate closed surface bound to the jaw node.
  Mesh build_jaw_mesh(float cell = 0.3f);  

  //! Both horns in the rest pose (pelvis frame), cream coloured, bound rigidly to the head bone.
  Mesh build_horn_mesh(float cell = 0.06f);  

  //! Toes of both feet in the rest pose (pelvis frame), cream, bound rigidly to the toes nodes.
  Mesh build_toe_mesh(float cell = 0.1f);  
  Mesh build_fore_toe_mesh(float cell = 0.1f);

  //! Dorsal spikes along neck, torso and tail (rest pose, pelvis frame). bone_of[v] = node each vertex binds to rigidly.
  Mesh build_spike_mesh(std::vector<int>& bone_of, float cell = 0.1f);

  //! Flat swept-back blades: cheek and jaw frills and a neck mane (rest pose, pelvis frame).
  //! bone_of[v] = node index each vertex binds to rigidly (head, jaw, or a neck bone).
  Mesh build_frill_mesh(const WingRig& rig, std::vector<int>& bone_of, float cell = 0.08f, int fore_toes = -1);

  //! Upper (head bone) and lower (jaw bone) teeth, ivory, rest pose, pelvis frame.
  Mesh build_teeth_mesh(std::vector<int>& bone_of, float cell = 0.05f);

  //! Wing arm and finger bones in the rest pose (pelvis frame), rigid capsules with ball joints.
  //! bone_of[v] = 0..21: +X wing 0..10, -X wing 11..21 (shoulder, elbow, wrist, then finger A, B x 4).
  Mesh build_wing_mesh(const WingRig& rig, std::vector<int>& bone_of, float cell = 0.1f);

  //! The body skin, linear-blend skinned to the spine nodes.
  class Skin
  {
    GLuint vao = 0, vbo = 0;
    GLuint ubo = 0;
    GLsizei count = 0;
    std::vector<HNode*> nodes;          // bone i is driven by nodes[i] (order of rest_bones())
    std::vector<glm::mat4> inv_bind;    // inverse of each node's world matrix at rest

  public:
    //! Call once, after build_spine() and spine.root->update_world(identity) in the rest pose.
    void init(const Spine& spine, const LegRig& legs, const WingRig& wings, float cell = 0.3f);
    //! Call after update_world() each frame.
    void render();
  };
}

#endif