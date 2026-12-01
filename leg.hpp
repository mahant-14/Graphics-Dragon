#ifndef _LEG_HPP_
#define _LEG_HPP_

#include "spine.hpp"

namespace drg
{
  //! Rest-pose dimensions shared with the skin builder (body.cpp)
  namespace leg_params
  {
    const glm::vec3 HIP_POS(5.0f, -2.5f, 6.0f);          // pelvis frame, x mirrored per side

    const float THIGH_LEN = 7.5f,  THIGH_R0 = 4.0f, THIGH_R1 = 2.5f;
    const float SHIN_LEN  = 6.5f,  SHIN_R0  = 2.5f, SHIN_R1  = 1.4f;
    const float META_LEN  = 5.0f,  META_R0  = 1.4f, META_R1  = 1.0f;
    const float TOE_LEN   = 4.0f,  TOE_R0   = 0.8f, TOE_R1   = 0.15f;
    const int   TOE_COUNT = 3;
    const float TOE_FAN   = 24.0f;                       // degrees between neighbouring toes

    // rest pitches relative to the parent bone. Absolute angles: 40, 130, 70, 10
    const float THIGH_REST = 40.0f, SHIN_REST = 90.0f, META_REST = -60.0f, TOE_REST = -60.0f;
  }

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