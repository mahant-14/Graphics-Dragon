#include "wing.hpp"
#include "shapes.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include <algorithm>
#include <iostream>

namespace drg
{
  namespace wing_params
  {
    const int RADIAL = 12;
    const glm::vec4 ARM_COLOR   (0.55f, 0.30f, 0.55f, 1.0f);
    const glm::vec4 FINGER_COLOR(0.45f, 0.25f, 0.50f, 1.0f);

    // shoulder position in the chest frame (x is mirrored per side)
    const glm::vec3 SHOULDER_POS(3.0f, 2.0f, WING_ROOT_Z);

    const float HUM_LEN  = 16.0f, HUM_R0  = 1.3f, HUM_R1  = 1.0f;
    const float FORE_LEN = 20.0f, FORE_R0 = 1.0f, FORE_R1 = 0.7f;
    const float PALM_LEN = 2.0f,  PALM_R0 = 0.7f, PALM_R1 = 0.6f;

    // fingers: leading edge first; fan angle is "swept back" in degrees
    const float FAN[NUM_FINGERS]   = {-25.0f, 8.0f, 40.0f, 75.0f};
    const float LEN_A[NUM_FINGERS] = { 20.0f, 18.0f, 14.0f, 10.0f};
    const float LEN_B[NUM_FINGERS] = { 18.0f, 15.0f, 12.0f,  8.0f};
    const float FING_R0 = 0.5f, FING_R1 = 0.35f, FING_R2 = 0.12f;
  }

  namespace
  {
    glm::vec4 shade(const glm::vec4& c) { return glm::vec4(glm::vec3(c) * 0.85f, c.a); }

    // One bone: a +Z frustum hanging off its joint; rest_yaw_deg turns the frame about Y
    HNode* bone(HNode* parent, const std::string& name, float r0, float r1, float len,
                const glm::vec4& color, const glm::vec3& at, float rest_yaw_deg)
    {
      Mesh m;
      generate_frustum(r0, r1, len, wing_params::RADIAL, color, m);
      HNode* n = new HNode(parent, name, m, at.x, at.y, at.z);
      n->set_rest(glm::rotate(glm::mat4(1.0f), glm::radians(rest_yaw_deg),
                              glm::vec3(0.0f, 1.0f, 0.0f)));
      return n;
    }

    // Limits are given in chain space (flap: - up / + down, sweep: + back);
    // raw ry = side * sweep, so the sweep range flips on the -X wing.
    void limit(HNode* n, float side, float fmin, float fmax, float smin, float smax)
    {
      float ymin = side > 0.0f ? smin : -smax;
      float ymax = side > 0.0f ? smax : -smin;
      n->set_rotation_limits(fmin, fmax, ymin, ymax, 0.0f, 0.0f);
    }

    Chain& part(Wing& w, int p) { return p == 0 ? w.arm : w.fingers[p - 1]; }

    const char* part_names[NUM_FINGERS + 1] = {"arm", "finger 1", "finger 2", "finger 3", "finger 4"};

    Wing build_wing(HNode* chest, float side)
    {
      using namespace wing_params;
      Wing w;
      w.side = side;
      w.arm.dir = 1.0f;
      w.arm.yaw_flip = side;

      glm::vec3 at(side * SHOULDER_POS.x, SHOULDER_POS.y, SHOULDER_POS.z);
      HNode* shoulder = bone(chest, "shoulder", HUM_R0, HUM_R1, HUM_LEN, ARM_COLOR, at, side * 90.0f);
      limit(shoulder, side, -70.0f, 50.0f, -25.0f, 60.0f);

      HNode* elbow = bone(shoulder, "elbow", FORE_R0, FORE_R1, FORE_LEN, shade(ARM_COLOR),
                          glm::vec3(0.0f, 0.0f, HUM_LEN), 0.0f);
      limit(elbow, side, -25.0f, 25.0f, -5.0f, 120.0f);

      HNode* wrist = bone(elbow, "wrist", PALM_R0, PALM_R1, PALM_LEN, ARM_COLOR,
                          glm::vec3(0.0f, 0.0f, FORE_LEN), 0.0f);
      limit(wrist, side, -30.0f, 30.0f, -30.0f, 80.0f);
      w.arm.joints = {shoulder, elbow, wrist};

      for (int f = 0; f < NUM_FINGERS; ++f)
      {
        Chain& c = w.fingers[f];
        c.dir = 1.0f;
        c.yaw_flip = side;
        std::string name = "finger" + std::to_string(f + 1);

        HNode* a = bone(wrist, name + "a", FING_R0, FING_R1, LEN_A[f], FINGER_COLOR,
                        glm::vec3(0.0f, 0.0f, PALM_LEN), side * FAN[f]);
        limit(a, side, -25.0f, 25.0f, -30.0f, 30.0f);

        HNode* b = bone(a, name + "b", FING_R1, FING_R2, LEN_B[f], shade(FINGER_COLOR),
                        glm::vec3(0.0f, 0.0f, LEN_A[f]), 0.0f);
        limit(b, side, -20.0f, 40.0f, -10.0f, 10.0f);
        w.tip_len[f] = LEN_B[f];
        c.joints = {a, b};
      }
      return w;
    }
  }

  // -- WingRig --

  void WingRig::select_part(int p)
  {
    active = true;
    sel_part = p;
    sel_joint = std::min(sel_joint, (int)part(wings[0], p).joints.size() - 1);
    std::cout << "Selected wing " << part_names[sel_part] << " joint " << sel_joint << std::endl;
  }

  void WingRig::select_joint(int step)
  {
    int n = (int)part(wings[0], sel_part).joints.size();
    sel_joint = (sel_joint + step + n) % n;
    std::cout << "Selected wing " << part_names[sel_part] << " joint " << sel_joint << std::endl;
  }

  void WingRig::cycle_sides()
  {
    sides = (sides + 1) % 3;
    static const char* names[3] = {"both wings", "+X wing only", "-X wing only"};
    std::cout << "Posing: " << names[sides] << std::endl;
  }

  void WingRig::bend(float pitch_deg, float yaw_deg, Scope scope)
  {
    for (int s = 0; s < 2; ++s)
      {
        if ((sides == 1 && s != 0) || (sides == 2 && s != 1)) continue;
        for (int p = 0; p <= NUM_FINGERS; ++p)
          {
            Chain& c = part(wings[s], p);
            for (int i = 0; i < (int)c.joints.size(); ++i)
              {
                bool hit = (scope == WHOLE_SPINE) ||
                           (p == sel_part && (scope == WHOLE_CHAIN || i == sel_joint));
                if (!hit) continue;
                c.curl_pitch(i, pitch_deg);
                c.curl_yaw(i, yaw_deg);
              }
          }
      }
  }

  void WingRig::reset()
  {
    for (int s = 0; s < 2; ++s)
      for (int p = 0; p <= NUM_FINGERS; ++p)
        part(wings[s], p).reset();
  }

  WingRig build_wings(HNode* chest)
  {
    WingRig rig;
    rig.wings[0] = build_wing(chest, +1.0f);
    rig.wings[1] = build_wing(chest, -1.0f);
    return rig;
  }
}