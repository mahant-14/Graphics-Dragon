#ifndef _ANIM_HPP_
#define _ANIM_HPP_

#include "spine.hpp"

namespace drg
{
  //! Idle motion of the spine at time t (seconds): a travelling wave down the neck and the tail
  //! and a slow chest nod. Writes absolute joint angles; call before update_world().
  void apply_idle(Spine& spine, float t);
}

#endif