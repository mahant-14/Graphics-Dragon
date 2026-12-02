#ifndef _SPINE_HPP_
#define _SPINE_HPP_

#include <vector>
#include "hierarchy_node.hpp"

namespace drg
{
  //! Skin colour at distance a along the body axis in the rest pose (0 = pelvis origin, + toward the
  //! head, - toward the tail tip); belly in 0..1 blends toward a pale underside.
  glm::vec4 body_color(float a, float belly);

  //! Repaint every vertex of m: a = a0 + dir * z (local z of the mesh), belly from the normal's local -y.
  void paint_body(Mesh& m, float a0, float dir);  

  //! Rest-pose dimensions shared with the skin builder (body.cpp)
  namespace spine_params
  {
    const float TORSO_LEN = 12.0f;                         // pelvis and chest each
    const float PELVIS_R0 = 4.0f, PELVIS_R1 = 5.0f, CHEST_R1 = 3.5f;
    const int   NECK_COUNT = 5;
    const float NECK_LEN = 5.0f, NECK_R1 = 1.3f;
    const int   TAIL_COUNT = 8;
    const float TAIL_LEN = 6.0f, TAIL_R1 = 0.3f;
  }
  
  //! Segments hanging one after another off a parent joint.
  struct Chain
  {
    std::vector<HNode*> joints;   // joints[0] is the base, back() the tip
    float yaw_flip = 1.0f;        // extra sign on yaw only (wings: +1 on the +X side, -1 on -X)    
    float dir = 1.0f;             // +1: segments extend along +Z, -1: along -Z

    //! Chain-space angles (independent of dir):
    //! +pitch curls the chain down (toward the belly), +yaw curls it toward +X.
    void curl_pitch(int i, float deg);
    void curl_yaw(int i, float deg);

    //! Absolute chain-space angles (same signs as curl_*), clamped to the joint limits
    void set_pitch(int i, float deg);
    void set_yaw(int i, float deg);
    
    void reset();
  };

  enum ChainID { TORSO = 0, NECK = 1, TAIL = 2, HEAD = 3, NUM_CHAINS = 4 };
  enum Scope   { ONE_JOINT, WHOLE_CHAIN, WHOLE_SPINE };

  struct Spine
  {
    HNode* root = NULL;              // pelvis; fixed, placed by the world matrix
    HNode* jaw  = NULL;              // child of chains[HEAD].joints[0]
    HNode* eyes[2] = {NULL, NULL};   // [0] = +X eye, [1] = -X eye (children of the head node)    
    Chain chains[NUM_CHAINS];        // TORSO has just the chest joint
    int sel_chain = NECK, sel_joint = 0;

    void select_chain(int c);
    void select_joint(int step);
    void bend(float pitch_deg, float yaw_deg, Scope scope);
    void open_jaw(float deg);        // + opens, - closes
    void reset();
  };

  Spine build_spine();
}

#endif