#ifndef _LEG_HPP_
#define _LEG_HPP_

#include "spine.hpp"

namespace drg
{
  //! Leg chain-space angles: +pitch = swing back, +yaw = splay outward.
  struct Leg
  {
    float side = 1.0f;       // +1: leg on the +X side, -1: on the -X side
    Chain chain;             // [hip, knee, ankle, toes]
  };

  //! Both legs plus pose-selection state. Shift and Ctrl mean the same thing here: whole leg.
  struct LegRig
  {
    Leg legs[2];             // [0] = +X, [1] = -X
    bool active = false;     // true while the leg keys are in control
    int sel_joint = 0;
    int sides = 0;           // 0 = both legs, 1 = +X only, 2 = -X only

    void select();
    void select_joint(int step);
    void cycle_sides();
    void bend(float pitch_deg, float yaw_deg, Scope scope);
    void reset();
  };

  LegRig build_legs(HNode* pelvis);
}

#endif