#include "anim.hpp"
#include <cmath>

namespace drg
{
  namespace anim_params
  {
    const float OMEGA = 1.2f;                         // rad/s: period about 5.2 s

    // neck: yaw and pitch waves, lag per joint 0.7 rad (about one S over 5 joints)
    const float NECK_LAG = 0.7f;
    const float NECK_YAW_AMP = 7.0f, NECK_PITCH_AMP = 4.0f;    // degrees per joint
    const float NECK_PITCH_SPEED = 0.7f, NECK_PITCH_PHASE = 1.0f;

    // tail: lateral whip growing toward the tip, small vertical sway
    const float TAIL_LAG = 0.5f;
    const float TAIL_YAW_BASE = 5.0f, TAIL_YAW_TIP = 14.0f;
    const float TAIL_PITCH_AMP = 3.0f;
    const float TAIL_PITCH_SPEED = 0.8f, TAIL_PITCH_PHASE = 0.5f;

    // chest: slow breathing nod (sin with no phase offset: zero at t = 0, see note on the membrane)
    const float CHEST_PITCH_AMP = 1.5f, CHEST_SPEED = 1.8f;
  }

  void apply_idle(Spine& spine, float t)
  {
    using namespace anim_params;

    Chain& neck = spine.chains[NECK];
    const int nn = (int)neck.joints.size();
    for (int i = 0; i < nn; ++i)
      {
        neck.set_yaw(i, NECK_YAW_AMP * sinf(OMEGA * t - NECK_LAG * i));
        neck.set_pitch(i, NECK_PITCH_AMP * sinf(NECK_PITCH_SPEED * OMEGA * t - NECK_LAG * i + NECK_PITCH_PHASE));
      }

    Chain& tail = spine.chains[TAIL];
    const int nt = (int)tail.joints.size();
    for (int i = 0; i < nt; ++i)
      {
        float k = (nt > 1) ? (float)i / (float)(nt - 1) : 0.0f;
        float amp = TAIL_YAW_BASE + (TAIL_YAW_TIP - TAIL_YAW_BASE) * k;
        tail.set_yaw(i, amp * sinf(OMEGA * t - TAIL_LAG * i));
        tail.set_pitch(i, TAIL_PITCH_AMP * sinf(TAIL_PITCH_SPEED * OMEGA * t - TAIL_LAG * i + TAIL_PITCH_PHASE));
      }

    Chain& torso = spine.chains[TORSO];
    torso.set_pitch((int)torso.joints.size() - 1, CHEST_PITCH_AMP * sinf(CHEST_SPEED * t));
  }
}