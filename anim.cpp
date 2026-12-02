#include "anim.hpp"
#include <cmath>
#include <algorithm>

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

    const float FLAP_HZ = 0.8f;
    const float SHOULDER_A = 30.0f;
    const float ELBOW_A = 12.0f,  ELBOW_LAG = 0.6f;
    const float WRIST_A = 18.0f,  WRIST_LAG = 1.2f;
    const float FING_A_A = 15.0f, FING_A_LAG = 1.6f;
    const float FING_B_A = 20.0f, FING_B_LAG = 2.0f;
    const float FING_STAGGER = 0.1f;                   // extra lag per finger: the fan ripples
    const float ELBOW_FOLD = 30.0f, FOLD_LAG = 0.3f;   // degrees of sweep-back on the upstroke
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

  namespace
  {
    // add dp / dy to joint i of a chain (chain-space pitch and yaw); absolute from rest when additive is false
    void flap_joint(Chain& c, int i, float dp, float dy, bool additive)
    {
      HNode* n = c.joints[i];
      float p = additive ? n->get_rx() * c.dir : 0.0f;
      float y = additive ? n->get_ry() * c.dir * c.yaw_flip : 0.0f;
      c.set_pitch(i, p + dp);
      c.set_yaw(i, y + dy);
    }
  }

  float free_flap_phase(float t) { return 6.2831853f * anim_params::FLAP_HZ * t; }

  void apply_flap(WingRig& rig, float w, float amp, bool additive)
  {
    using namespace anim_params;

    for (int s = 0; s < 2; ++s)
      {
        Wing& wing = rig.wings[s];

        flap_joint(wing.arm, 0, amp * SHOULDER_A * sinf(w), 0.0f, additive);
        flap_joint(wing.arm, 1, amp * ELBOW_A * sinf(w - ELBOW_LAG),
                   amp * ELBOW_FOLD * std::max(0.0f, -cosf(w - FOLD_LAG)), additive);
        flap_joint(wing.arm, 2, amp * WRIST_A * sinf(w - WRIST_LAG), 0.0f, additive);

        for (int f = 0; f < NUM_FINGERS; ++f)
          {
            float stagger = FING_STAGGER * f;
            flap_joint(wing.fingers[f], 0, amp * FING_A_A * sinf(w - FING_A_LAG - stagger), 0.0f, additive);
            flap_joint(wing.fingers[f], 1, amp * FING_B_A * sinf(w - FING_B_LAG - stagger), 0.0f, additive);
          }
      }
  }
}