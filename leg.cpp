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
    const glm::vec4 LEG_COLOR(0.35f, 0.50f, 0.30f, 1.0f);
    const glm::vec4 TOE_COLOR(0.85f, 0.80f, 0.60f, 1.0f);

    const float LEG_U_REP = 3.0f;

    const glm::vec3 HIP_POS(5.0f, -2.5f, 6.0f);          // pelvis frame, x mirrored per side

    const float THIGH_LEN = 7.5f,  THIGH_R0 = 4.0f, THIGH_R1 = 2.5f;
    const float SHIN_LEN  = 6.5f,  SHIN_R0  = 2.5f, SHIN_R1  = 1.4f;
    const float META_LEN  = 5.0f,  META_R0  = 1.4f, META_R1  = 1.0f;
    const float TOE_LEN   = 4.0f,  TOE_R0   = 0.8f, TOE_R1   = 0.15f;
    const int   TOE_COUNT = 3;
    const float TOE_FAN   = 24.0f;                       // degrees between neighbouring toes

    // rest pitches (relative to the parent bone). Absolute angles: 40, 130, 70, 10
    const float THIGH_REST = 40.0f, SHIN_REST = 90.0f, META_REST = -60.0f, TOE_REST = -60.0f;

  }

  namespace
  {
    glm::vec4 shade(const glm::vec4& c) { return glm::vec4(glm::vec3(c) * 0.85f, c.a); }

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

    Leg build_leg(HNode* pelvis, float side)
    {
      using namespace leg_params;
      Leg leg;
      leg.side = side;
      leg.chain.dir = 1.0f;
      leg.chain.yaw_flip = side;

      float s_hip  = frustum_v_span(THIGH_R0, THIGH_R1, THIGH_LEN, LEG_U_REP);
      float s_knee = frustum_v_span(SHIN_R0,  SHIN_R1,  SHIN_LEN,  LEG_U_REP);
      float s_ank  = frustum_v_span(META_R0,  META_R1,  META_LEN,  LEG_U_REP);

      HNode* hip = bone(pelvis, "hip",
                  cone(THIGH_R0, THIGH_R1, THIGH_LEN, LEG_COLOR, LEG_U_REP, 0.0f, s_hip),
                  glm::vec3(side * HIP_POS.x, HIP_POS.y, HIP_POS.z), THIGH_REST, tex_scales);
      limit(hip, side, -40.0f, 40.0f, -10.0f, 35.0f);

      HNode* knee = bone(hip, "knee",
                   cone(SHIN_R0, SHIN_R1, SHIN_LEN, shade(LEG_COLOR), LEG_U_REP, s_hip, s_hip + s_knee),
                   glm::vec3(0.0f, 0.0f, THIGH_LEN), SHIN_REST, tex_scales);
      limit(knee, side, -35.0f, 45.0f, 0.0f, 0.0f);

      HNode* ankle = bone(knee, "ankle",
                    cone(META_R0, META_R1, META_LEN, LEG_COLOR, LEG_U_REP, s_hip + s_knee, s_hip + s_knee + s_ank),
                    glm::vec3(0.0f, 0.0f, SHIN_LEN), META_REST, tex_scales);
      limit(ankle, side, -30.0f, 50.0f, -10.0f, 10.0f);

      // three toes fanned about the toe frame's Y axis, merged into one node
      Mesh toes;
      for (int t = 0; t < TOE_COUNT; ++t)
        {
          float phi = (t - (TOE_COUNT - 1) * 0.5f) * TOE_FAN;
          toes.append(cone(TOE_R0, TOE_R1, TOE_LEN, TOE_COLOR),
                      glm::rotate(glm::mat4(1.0f), glm::radians(phi), glm::vec3(0.0f, 1.0f, 0.0f)));
        }
      HNode* foot = bone(ankle, "toes", toes, glm::vec3(0.0f, 0.0f, META_LEN), TOE_REST);
      limit(foot, side, -30.0f, 60.0f, -15.0f, 15.0f);

      leg.chain.joints = {hip, knee, ankle, foot};
      return leg;
    }
  }

  // -- LegRig --

  static const char* joint_names[4] = {"hip", "knee", "ankle", "toes"};

  void LegRig::select()
  {
    active = true;
    std::cout << "Selected leg " << joint_names[sel_joint] << std::endl;
  }

  void LegRig::select_joint(int step)
  {
    int n = (int)legs[0].chain.joints.size();
    sel_joint = (sel_joint + step + n) % n;
    std::cout << "Selected leg " << joint_names[sel_joint] << std::endl;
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
        Chain& c = legs[s].chain;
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
    for (int s = 0; s < 2; ++s) legs[s].chain.reset();
  }

  LegRig build_legs(HNode* pelvis)
  {
    LegRig rig;
    rig.legs[0] = build_leg(pelvis, +1.0f);
    rig.legs[1] = build_leg(pelvis, -1.0f);
    return rig;
  }
}