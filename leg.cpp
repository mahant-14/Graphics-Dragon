#include "leg.hpp"
#include "shapes.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include <iostream>
#include "textures.hpp"

namespace drg
{
  namespace leg_params
  {
    const int RADIAL = 12;
    const glm::vec4 TOE_COLOR(0.85f, 0.80f, 0.60f, 1.0f);
    const float LEG_U_REP = 3.0f;
  }

  LegDims hind_dims()
  {
    using namespace leg_params;
    return LegDims{HIP_POS,
                   THIGH_LEN, THIGH_R0, THIGH_R1,
                   SHIN_LEN,  SHIN_R0,  SHIN_R1,
                   META_LEN,  META_R0,  META_R1,
                   TOE_LEN,   TOE_R0,   TOE_R1,
                   THIGH_REST, SHIN_REST, META_REST, TOE_REST};
  }

  LegDims fore_dims()
  {
    return LegDims{glm::vec3(4.0f, -3.0f, 10.0f),          // hip 0.5 lower: the thigh top drops below the downstroke edge
                   5.8f, 3.2f, 2.0f,
                   5.2f, 2.0f, 1.2f,
                   3.5f, 1.2f, 0.9f,                        // meta 4.0 -> 3.5: the ankle sits 0.5 lower, so the toes land where they did
                   3.0f, 0.7f, 0.15f,
                   110.0f, -35.0f, 20.0f, -75.0f};
  }

  namespace
  {
    // a +Z bone whose frame is pitched by rest_pitch_deg at joint angle 0
    HNode* bone(HNode* parent, const std::string& name, const Mesh& m,
                const glm::vec3& at, float rest_pitch_deg, GLuint tex = 0)
    {
      HNode* n = new HNode(parent, name, m, at.x, at.y, at.z, tex);
      n->set_rest(glm::rotate(glm::mat4(1.0f), glm::radians(rest_pitch_deg),
                              glm::vec3(1.0f, 0.0f, 0.0f)));
      return n;
    }

    Mesh cone(float r0, float r1, float len, const glm::vec4& color,
          float u_rep = 1.0f, float v0 = 0.0f, float v1 = 1.0f)
    {
      Mesh m;
      generate_frustum(r0, r1, len, leg_params::RADIAL, color, m, u_rep, v0, v1);
      return m;
    }

    // chain-space limits: pitch is raw rx; raw ry = side * yaw, so the yaw range flips on -X
    void limit(HNode* n, float side, float pmin, float pmax, float ymin, float ymax)
    {
      float rymin = side > 0.0f ? ymin : -ymax;
      float rymax = side > 0.0f ? ymax : -ymin;
      n->set_rotation_limits(pmin, pmax, rymin, rymax, 0.0f, 0.0f);
    }

    Leg build_leg(HNode* parent, float side, const LegDims& d, const std::string& tag)
    {
      using namespace leg_params;
      Leg leg;
      leg.side = side;
      leg.chain.dir = 1.0f;
      leg.chain.yaw_flip = side;

      const glm::vec4 leg_color = body_color(5.0f, 0.0f);

      float s_hip  = frustum_v_span(d.thigh_r0, d.thigh_r1, d.thigh_len, LEG_U_REP);
      float s_knee = frustum_v_span(d.shin_r0,  d.shin_r1,  d.shin_len,  LEG_U_REP);
      float s_ank  = frustum_v_span(d.meta_r0,  d.meta_r1,  d.meta_len,  LEG_U_REP);

      HNode* hip = bone(parent, tag + "hip",
                  cone(d.thigh_r0, d.thigh_r1, d.thigh_len, leg_color, LEG_U_REP, 0.0f, s_hip),
                  glm::vec3(side * d.hip_pos.x, d.hip_pos.y, d.hip_pos.z), d.thigh_rest, tex_scales);
      limit(hip, side, -40.0f, 40.0f, -10.0f, 35.0f);

      HNode* knee = bone(hip, tag + "knee",
                   cone(d.shin_r0, d.shin_r1, d.shin_len, leg_color, LEG_U_REP, s_hip, s_hip + s_knee),
                   glm::vec3(0.0f, 0.0f, d.thigh_len), d.shin_rest, tex_scales);
      limit(knee, side, -35.0f, 45.0f, 0.0f, 0.0f);

      HNode* ankle = bone(knee, tag + "ankle",
                    cone(d.meta_r0, d.meta_r1, d.meta_len, leg_color, LEG_U_REP, s_hip + s_knee, s_hip + s_knee + s_ank),
                    glm::vec3(0.0f, 0.0f, d.shin_len), d.meta_rest, tex_scales);
      limit(ankle, side, -30.0f, 50.0f, -10.0f, 10.0f);

      // three toes fanned about the toe frame's Y axis, merged into one node
      Mesh toes;
      for (int t = 0; t < TOE_COUNT; ++t)
        {
          float phi = (t - (TOE_COUNT - 1) * 0.5f) * TOE_FAN;
          toes.append(cone(d.toe_r0, d.toe_r1, d.toe_len, TOE_COLOR),
                      glm::rotate(glm::mat4(1.0f), glm::radians(phi), glm::vec3(0.0f, 1.0f, 0.0f)));
        }
      HNode* foot = bone(ankle, tag + "toes", toes, glm::vec3(0.0f, 0.0f, d.meta_len), d.toe_rest);
      limit(foot, side, -30.0f, 60.0f, -15.0f, 15.0f);

      leg.chain.joints = {hip, knee, ankle, foot};
      return leg;
    }
  }

  // -- LegRig --

  static const char* joint_names[4] = {"hip", "knee", "ankle", "toes"};
  static const char* pair_names[2]  = {"hind", "fore"};

  void LegRig::select(int p)
  {
    if (p == 1 && count < 4)
      {
        std::cout << "This build has no forelegs (run ./dragon dragon)" << std::endl;
        p = 0;
      }
    active = true;
    pair = p;
    std::cout << "Selected " << pair_names[pair] << " leg " << joint_names[sel_joint] << std::endl;
  }

  void LegRig::select_joint(int step)
  {
    int n = (int)legs[0].chain.joints.size();
    sel_joint = (sel_joint + step + n) % n;
    std::cout << "Selected " << pair_names[pair] << " leg " << joint_names[sel_joint] << std::endl;
  }

  void LegRig::cycle_sides()
  {
    sides = (sides + 1) % 3;
    static const char* names[3] = {"both legs", "+X leg only", "-X leg only"};
    std::cout << "Posing: " << names[sides] << std::endl;
  }

  void LegRig::bend(float pitch_deg, float yaw_deg, Scope scope)
  {
    for (int s = 0; s < 2; ++s)
      {
        if ((sides == 1 && s != 0) || (sides == 2 && s != 1)) continue;
        Chain& c = legs[2 * pair + s].chain;
        for (int i = 0; i < (int)c.joints.size(); ++i)
          {
            if (scope == ONE_JOINT && i != sel_joint) continue;
            c.curl_pitch(i, pitch_deg);
            c.curl_yaw(i, yaw_deg);
          }
      }
  }

  void LegRig::reset()
  {
    for (int s = 0; s < count; ++s) legs[s].chain.reset();
  }

  LegRig build_legs(HNode* pelvis, HNode* chest)
  {
    LegRig rig;
    const LegDims hind = hind_dims();
    rig.legs[0] = build_leg(pelvis, +1.0f, hind, "hind_");
    rig.legs[1] = build_leg(pelvis, -1.0f, hind, "hind_");
    rig.count = 2;
    if (chest != NULL)
      {
        const LegDims fore = fore_dims();
        rig.legs[2] = build_leg(chest, +1.0f, fore, "fore_");
        rig.legs[3] = build_leg(chest, -1.0f, fore, "fore_");
        rig.count = 4;
      }
    return rig;
  }
}