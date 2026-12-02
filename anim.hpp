#ifndef _ANIM_HPP_
#define _ANIM_HPP_

#include "spine.hpp"
#include "wing.hpp"

namespace drg
{
  //! Idle motion of the spine at time t (seconds): a travelling wave down the neck and the tail
  //! and a slow chest nod. Writes absolute joint angles; call before update_world().
  void apply_idle(Spine& spine, float t);

  //! Wing flap: phase w (radians) and amplitude scale amp. additive = true adds to the current joint angles
  //! (use while a keyframe pose is rewritten every frame); false sets absolute angles from the rest pose.
  void apply_flap(WingRig& rig, float w, float amp, bool additive);

  //! Phase of the constant-rate flap used in free mode
  float free_flap_phase(float t);
}

#endif