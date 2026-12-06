#ifndef _WING_HPP_
#define _WING_HPP_

#include "spine.hpp"

namespace drg
{
  const int NUM_FINGERS = 4;
  //! Shoulder position along the chest (chest frame z). 7 = the original wyvern placement; smaller = further back.
  //! Used by the wing joint (wing.cpp), the flight-muscle bulge (body.cpp) and the membrane flank anchor (membrane.cpp).
  const float WING_ROOT_Z = 3.0f;

  //! Chain-space angles for wing chains: +pitch = flap down, +yaw = sweep back
  struct Wing
  {
    float side = 1.0f;                 // +1: wing on the +X side, -1: on the -X side
    Chain arm;                         // [shoulder, elbow, wrist]
    Chain fingers[NUM_FINGERS];        // each [bone A, bone B], hung off the wrist
    float tip_len[NUM_FINGERS];        // length of each finger's bone B (its tip is not a node)    
  };

  //! Both wings plus the selection state for posing them.
  //! Parts: 0 = arm, 1..4 = finger 1..4.  Scope WHOLE_SPINE means "whole wing" here.
  struct WingRig
  {
    Wing wings[2];                     // [0] = +X side, [1] = -X side
    bool active = false;               // true while the wing keys (5-9) are in control
    int sel_part = 0, sel_joint = 0;
    int sides = 0;                     // 0 = both wings, 1 = +X only, 2 = -X only

    void select_part(int p);
    void select_joint(int step);
    void cycle_sides();
    void bend(float pitch_deg, float yaw_deg, Scope scope);
    void reset();
  };

  WingRig build_wings(HNode* chest);
}

#endif