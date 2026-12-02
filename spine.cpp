#include "spine.hpp"
#include "shapes.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include <algorithm>
#include <iostream>
#include "textures.hpp"

namespace drg
{
  namespace spine_params
  {
    const int RADIAL = 16;

    // scales around the body: 4 scales per tile, so BODY_U_REP * 4 around every segment.
    // Scale pitch is about circumference / (4 * BODY_U_REP), e.g. 2.1 units at r = 4, 0.7 at r = 1.3.
    const float BODY_U_REP = 3.0f;

    // -- torso --
    const float CHEST_PITCH = 15.0f, CHEST_YAW = 15.0f;

    // -- neck (starts at the far end of the chest) --
    const float NECK_PITCH = 30.0f, NECK_YAW = 30.0f;

    // -- tail (starts at the pelvis origin, runs along -Z) --
    const float TAIL_PITCH = 20.0f, TAIL_YAW = 25.0f;

    // -- head (frame: origin at the neck tip, +Z forward) --
    const glm::vec4 HORN_COLOR(0.90f, 0.88f, 0.75f, 1.0f);
    const float HEAD_PITCH = 35.0f, HEAD_YAW = 40.0f;
    const float SKULL_R0 = 1.8f, SKULL_R1 = 1.5f, SKULL_LEN = 3.5f;
    const float SKULL_SY = 0.75f, SKULL_Y = 0.2f;
    const float SNOUT_R0 = 1.5f, SNOUT_R1 = 0.8f, SNOUT_LEN = 5.0f;
    const float SNOUT_SX = 0.9f, SNOUT_SY = 0.55f, SNOUT_Y = 0.35f;
    const float JAW_R0 = 1.1f, JAW_R1 = 0.45f, JAW_LEN = 7.4f;
    const float JAW_SX = 0.8f, JAW_SY = 0.3f, JAW_LIFT = 2.5f;
    const glm::vec3 JAW_HINGE(0.0f, -0.6f, 0.8f);
    const float JAW_MAX = 40.0f;
    const float HORN_R0 = 0.35f, HORN_R1 = 0.05f, HORN_LEN = 3.5f;
    const float HORN_UP = 35.0f, HORN_SPLAY = 25.0f;
    const glm::vec3 HORN_BASE(0.9f, 1.1f, 0.8f);

    // -- eye --
    const float EYE_R = 0.55f, EYE_YAW = 55.0f;           // yaw turns the pupil outward
    const glm::vec3 EYE_POS(1.15f, 0.5f, 2.3f);           // head frame, x mirrored per side
  }

  namespace
  {
    float smooth01(float t)
    {
      t = std::min(1.0f, std::max(0.0f, t));
      return t * t * (3.0f - 2.0f * t);
    }

    // v advance per unit length at radius r, so texels stay square (the rate frustum_v_span integrates)
    float dv_dz(float r, float u_rep) { return u_rep / (6.2831853f * r); }

    // count+1 radii, linear from r_start to r_end
    std::vector<float> taper(float r_start, float r_end, int count)
    {
      std::vector<float> r(count + 1);
      for (int k = 0; k <= count; ++k)
        r[k] = r_start + (r_end - r_start) * (float)k / (float)count;
      return r;
    }

    // HNode::inc_*/dec_* clamp only one side, so never pass them a negative step
    void bend_x(HNode* n, float deg) { if (deg > 0.0f) n->inc_rx(deg); else if (deg < 0.0f) n->dec_rx(-deg); }
    void bend_y(HNode* n, float deg) { if (deg > 0.0f) n->inc_ry(deg); else if (deg < 0.0f) n->dec_ry(-deg); }

    // one cone, transformed by M, appended to dst
    void add_cone(Mesh& dst, float r0, float r1, float len,
                  const glm::vec4& color, const glm::mat4& M,
                  float u_rep = 1.0f, float v0 = 0.0f, float v1 = 1.0f)
    {
      Mesh tmp;
      generate_frustum(r0, r1, len, spine_params::RADIAL, color, tmp, u_rep, v0, v1);
      dst.append(tmp, M);
    }

    glm::mat4 scale_xyz(float x, float y, float z)
    {
      return glm::scale(glm::mat4(1.0f), glm::vec3(x, y, z));
    }
    glm::mat4 move(const glm::vec3& t) { return glm::translate(glm::mat4(1.0f), t); }
    glm::mat4 turn(float deg, const glm::vec3& axis)
    {
      return glm::rotate(glm::mat4(1.0f), glm::radians(deg), axis);
    }

    // radii[k] is the radius at joint k; segment i runs radii[i] -> radii[i+1].
    // dir = +1 extends along +Z, -1 along -Z (mesh rotated 180 degrees about Y).
    // v_start: texture v at the chain's base. a_start: body coordinate of the base (see body_color).
    Chain build_chain(HNode* parent, const std::string& name,
                      const std::vector<float>& radii, float seg_len, float dir,
                      const glm::vec3& attach,
                      float max_pitch, float max_yaw,
                      float v_start, float a_start, float* v_end = NULL)
    {
      Chain chain;
      chain.dir = dir;

      const glm::mat4 turn_around = glm::rotate(glm::mat4(1.0f), glm::radians(180.0f),
                                                glm::vec3(0.0f, 1.0f, 0.0f));
      const float U = spine_params::BODY_U_REP;
      const glm::vec4 white(1.0f);                  // placeholder: paint_body sets the real colours
      Mesh seg, ball, mesh;
      HNode* prev = parent;
      int count = (int)radii.size() - 1;
      float v = v_start, a = a_start;

      for (int i = 0; i < count; ++i)
        {
          float span = frustum_v_span(radii[i], radii[i + 1], seg_len, U);
          if (dir > 0.0f) generate_frustum(radii[i], radii[i + 1], seg_len, spine_params::RADIAL, white, seg,
                                           U, v, v + span);
          else            generate_frustum(radii[i], radii[i + 1], seg_len, spine_params::RADIAL, white, seg,
                                           -U, v, v - span);        // tail: u and v both reversed

          // ball on this node's joint (not on the root): hides the wedge that opens when the joint bends.
          // Built in the same local +Z frame as the frustum, so the tail's turn-around handles it too.
          if (prev != NULL)
            {
              generate_joint_ball(radii[i], 8, 16, white, ball, dir * U, v, dir * dv_dz(radii[i], U));
              seg.append(ball);
            }
          v += dir * span;

          paint_body(seg, a, dir);                  // local frame, before the tail's turn-around (y is unchanged by it)
          a += dir * seg_len;

          mesh.clear();
          if (dir > 0.0f) mesh.append(seg);
          else            mesh.append(seg, turn_around);

          glm::vec3 at = (i == 0) ? attach : glm::vec3(0.0f, 0.0f, dir * seg_len);
          HNode* node = new HNode(prev, name + std::to_string(i), mesh, at.x, at.y, at.z, tex_scales);
          node->set_rotation_limits(-max_pitch, max_pitch, -max_yaw, max_yaw, 0.0f, 0.0f);

          chain.joints.push_back(node);
          prev = node;
        }

      if (v_end) *v_end = v;
      return chain;
    }
  }

  namespace
  {
    // head + jaw + horns + eyes on the tip of the neck; returns the jaw node.
    // v_start: where the neck's v ended, so the scale lattice continues over the head.
    HNode* build_head(HNode* neck_tip, Chain& chain, float v_start, HNode** eyes_out)
    {
      using namespace spine_params;
      const glm::vec3 X(1.0f, 0.0f, 0.0f), Y(0.0f, 1.0f, 0.0f);
      const glm::vec4 white(1.0f);                       // placeholder: paint_body sets the real colours
      const float HEAD_A = 2.0f * TORSO_LEN + NECK_COUNT * NECK_LEN;   // body coordinate of the neck tip

      float s_skull = frustum_v_span(SKULL_R0, SKULL_R1, SKULL_LEN, BODY_U_REP);
      float s_snout = frustum_v_span(SNOUT_R0, SNOUT_R1, SNOUT_LEN, BODY_U_REP);
      float s_jaw   = frustum_v_span(JAW_R0,   JAW_R1,   JAW_LEN,   BODY_U_REP);

      Mesh mesh;
      add_cone(mesh, SKULL_R0, SKULL_R1, SKULL_LEN, white,
               move(glm::vec3(0.0f, SKULL_Y, 0.0f)) * scale_xyz(1.0f, SKULL_SY, 1.0f),
               BODY_U_REP, v_start, v_start + s_skull);
      add_cone(mesh, SNOUT_R0, SNOUT_R1, SNOUT_LEN, white,
               move(glm::vec3(0.0f, SNOUT_Y, SKULL_LEN)) * scale_xyz(SNOUT_SX, SNOUT_SY, 1.0f),
               BODY_U_REP, v_start + s_skull, v_start + s_skull + s_snout);

      // ball over the neck-head joint: the skull's back face is wider than the neck, so the neck side opens
      Mesh neck_ball;
      generate_joint_ball(NECK_R1, 8, 16, white, neck_ball,
                          BODY_U_REP, v_start, dv_dz(NECK_R1, BODY_U_REP));
      mesh.append(neck_ball);

      paint_body(mesh, HEAD_A, +1.0f);

      HNode* head = new HNode(neck_tip, "head", mesh, 0.0f, 0.0f, NECK_LEN, tex_scales);
      head->set_rotation_limits(-HEAD_PITCH, HEAD_PITCH, -HEAD_YAW, HEAD_YAW, 0.0f, 0.0f);
      chain.dir = +1.0f;
      chain.joints.push_back(head);

      // horns: own node so they stay smooth and untextured.
      // +Z cone -> tilt up (negative rx) -> swing to point backward, splayed outward
      Mesh horns;
      for (int side = -1; side <= 1; side += 2)
        {
          float phi = 180.0f - side * HORN_SPLAY;      // side = +1 is the +X horn
          glm::mat4 M = move(glm::vec3(side * HORN_BASE.x, HORN_BASE.y, HORN_BASE.z))
                      * turn(phi, Y) * turn(-HORN_UP, X);
          add_cone(horns, HORN_R0, HORN_R1, HORN_LEN, HORN_COLOR, M);
        }
      new HNode(head, "horns", horns, 0.0f, 0.0f, 0.0f);

      // eyes: the painted front of the ball faces +Z, the rest rotation turns it outward
      Mesh eye_ball;
      generate_sphere(EYE_R, 16, 24, white, eye_ball);
      for (int side = -1; side <= 1; side += 2)
        {
          HNode* eye = new HNode(head, side > 0 ? "eye_r" : "eye_l", eye_ball,
                                 side * EYE_POS.x, EYE_POS.y, EYE_POS.z, tex_eye);
          eye->set_rest(turn(side * EYE_YAW, Y));
          eyes_out[side > 0 ? 0 : 1] = eye;
        }

      // jaw: hangs off the hinge, extends along +Z, rest pose slightly lifted
      mesh.clear();
      add_cone(mesh, JAW_R0, JAW_R1, JAW_LEN, white,
               turn(-JAW_LIFT, X) * scale_xyz(JAW_SX, JAW_SY, 1.0f),
               BODY_U_REP, 0.0f, s_jaw);
      paint_body(mesh, HEAD_A + JAW_HINGE.z, +1.0f);
      HNode* jaw = new HNode(head, "jaw", mesh, JAW_HINGE.x, JAW_HINGE.y, JAW_HINGE.z, tex_scales);
      jaw->set_rotation_limits(0.0f, JAW_MAX, 0.0f, 0.0f, 0.0f, 0.0f);
      return jaw;
    }
  }

  // -- body colour --

  glm::vec4 body_color(float a, float belly)
  {
    // function-local so nothing depends on static initialisation order
    struct Stop { float a; glm::vec3 c; };
    static const Stop stops[] = {
      { -50.0f, glm::vec3(0.62f, 0.28f, 0.10f) },   // tail tip: burnt orange
      { -15.0f, glm::vec3(0.55f, 0.42f, 0.15f) },   // ochre
      {   5.0f, glm::vec3(0.25f, 0.52f, 0.28f) },   // pelvis and torso: green
      {  30.0f, glm::vec3(0.20f, 0.42f, 0.58f) },   // neck: teal-blue
      {  60.0f, glm::vec3(0.28f, 0.50f, 0.52f) }    // head
    };
    const int n = (int)(sizeof(stops) / sizeof(stops[0]));
    static const glm::vec3 pale(0.86f, 0.78f, 0.52f);

    glm::vec3 c = stops[n - 1].c;
    if (a <= stops[0].a) c = stops[0].c;
    else
      for (int i = 0; i + 1 < n; ++i)
        if (a <= stops[i + 1].a)
          {
            float t = smooth01((a - stops[i].a) / (stops[i + 1].a - stops[i].a));
            c = glm::mix(stops[i].c, stops[i + 1].c, t);
            break;
          }

    c = glm::mix(c, pale, 0.75f * belly);
    return glm::vec4(c, 1.0f);
  }

  void paint_body(Mesh& m, float a0, float dir)
  {
    for (std::size_t i = 0; i < m.size(); ++i)
      {
        float belly = smooth01((-m.normals[i].y - 0.15f) / 0.6f);   // 1 when the surface faces down
        m.colors[i] = body_color(a0 + dir * m.positions[i].z, belly);
      }
  }

  // -- Chain --

  void Chain::curl_pitch(int i, float deg) { bend_x(joints[i], dir * deg); }
  void Chain::curl_yaw(int i, float deg)   { bend_y(joints[i], dir * yaw_flip * deg); }

  void Chain::set_pitch(int i, float deg)
  {
    HNode* n = joints[i];
    n->set_rotation(dir * deg, n->get_ry(), n->get_rz());
  }

  void Chain::set_yaw(int i, float deg)
  {
    HNode* n = joints[i];
    n->set_rotation(n->get_rx(), dir * yaw_flip * deg, n->get_rz());
  }
  
  void Chain::reset()
  {
    for (std::size_t i = 0; i < joints.size(); ++i)
      joints[i]->reset();
  }

  // -- Spine --

  static const char* chain_names[NUM_CHAINS] = {"torso", "neck", "tail", "head"};

  void Spine::open_jaw(float deg)
  {
    if (deg > 0.0f) jaw->inc_rx(deg); else jaw->dec_rx(-deg);
  }

  void Spine::select_chain(int c)
  {
    sel_chain = c;
    sel_joint = std::min(sel_joint, (int)chains[c].joints.size() - 1);
    std::cout << "Selected " << chain_names[sel_chain] << " joint " << sel_joint << std::endl;
  }

  void Spine::select_joint(int step)
  {
    int n = (int)chains[sel_chain].joints.size();
    sel_joint = (sel_joint + step + n) % n;
    std::cout << "Selected " << chain_names[sel_chain] << " joint " << sel_joint << std::endl;
  }

  void Spine::bend(float pitch_deg, float yaw_deg, Scope scope)
  {
    for (int c = 0; c < NUM_CHAINS; ++c)
      for (int i = 0; i < (int)chains[c].joints.size(); ++i)
        {
          bool hit = (scope == WHOLE_SPINE) ||
                     (c == sel_chain && (scope == WHOLE_CHAIN || i == sel_joint));
          if (!hit) continue;
          chains[c].curl_pitch(i, pitch_deg);
          chains[c].curl_yaw(i, yaw_deg);
        }
  }

  void Spine::reset()
  {
    root->reset();
    for (int c = 0; c < NUM_CHAINS; ++c)
      chains[c].reset();
    jaw->reset();
  }

  Spine build_spine()
  {
    using namespace spine_params;
    Spine s;

    // pelvis + chest as one +Z chain; the pelvis becomes the fixed root
    float chest_v = 0.0f;
    Chain body = build_chain(NULL, "torso", std::vector<float>{PELVIS_R0, PELVIS_R1, CHEST_R1},
                             TORSO_LEN, +1.0f, glm::vec3(0.0f),
                             CHEST_PITCH, CHEST_YAW, 0.0f, 0.0f, &chest_v);
    s.root = body.joints.front();
    s.root->set_rotation_limits(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    body.joints.erase(body.joints.begin());
    s.chains[TORSO] = body;
    HNode* chest = s.chains[TORSO].joints.back();

    // neck: hangs off the far end of the chest segment
    float neck_v = 0.0f;
    s.chains[NECK] = build_chain(chest, "neck", taper(CHEST_R1, NECK_R1, NECK_COUNT),
                                 NECK_LEN, +1.0f, glm::vec3(0.0f, 0.0f, TORSO_LEN),
                                 NECK_PITCH, NECK_YAW, chest_v, 2.0f * TORSO_LEN, &neck_v);

    // tail: hangs off the pelvis origin and runs along -Z
    s.chains[TAIL] = build_chain(s.root, "tail", taper(PELVIS_R0, TAIL_R1, TAIL_COUNT),
                                 TAIL_LEN, -1.0f, glm::vec3(0.0f),
                                 TAIL_PITCH, TAIL_YAW, 0.0f, 0.0f);

    // head + jaw: on the far end of the last neck segment
    s.jaw = build_head(s.chains[NECK].joints.back(), s.chains[HEAD], neck_v, s.eyes);
    return s;
  }
}