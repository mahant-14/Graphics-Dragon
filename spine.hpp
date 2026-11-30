#ifndef _SPINE_HPP_
#define _SPINE_HPP_

#include <vector>
#include "hierarchy_node.hpp"

namespace drg
{
  //! one skin colour for the whole body, so the dragon reads as a single animal
  const glm::vec4 BODY_COLOR(0.28f, 0.52f, 0.30f, 1.0f);
  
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
    void reset();
  };

  enum ChainID { TORSO = 0, NECK = 1, TAIL = 2, HEAD = 3, NUM_CHAINS = 4 };
  enum Scope   { ONE_JOINT, WHOLE_CHAIN, WHOLE_SPINE };

  struct Spine
  {
    HNode* root = NULL;              // pelvis; fixed, placed by the world matrix
    HNode* jaw  = NULL;              // child of chains[HEAD].joints[0]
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