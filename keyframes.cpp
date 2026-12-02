#include "keyframes.hpp"
#include "spine.hpp"
#include "wing.hpp"
#include "leg.hpp"
#include "glm/glm.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

extern drg::Spine spine;
extern drg::WingRig wing_rig;
extern drg::LegRig leg_rig;
extern glm::vec3 dragon_pos;
extern float dragon_heading;
extern bool follow_cam, cam_snap, idle_on;
extern GLfloat c_yaw, c_pitch, c_dist, f_yaw, f_pitch, f_dist;

namespace drg
{
  namespace
  {
    // One class for saving, loading and (later) interpolating: the same visit order every time.
    class StateStream
    {
    public:
      StateStream(std::vector<float>& d, std::vector<char>* s, bool read) : data(d), is_step(s), reading(read), pos(0) {}

      void num(float& v)  { io(v, false); }
      void flag(bool& b)  { float f = b ? 1.0f : 0.0f; io(f, true); b = f > 0.5f; }

      bool is_reading() const { return reading; }
      size_t position() const { return reading ? pos : data.size(); }

    private:
      void io(float& v, bool step)
      {
        if (reading) v = data[pos++];
        else { data.push_back(v); is_step->push_back(step); }
      }

      std::vector<float>& data;
      std::vector<char>* is_step;
      bool reading;
      size_t pos;
    };

    // every joint, in a fixed order: spine chains, jaw, wings (arm, then fingers), legs
    std::vector<HNode*> all_joints()
    {
      std::vector<HNode*> j;
      auto add = [&](const Chain& c) { for (HNode* n : c.joints) j.push_back(n); };
      for (int c = 0; c < NUM_CHAINS; ++c) add(spine.chains[c]);
      j.push_back(spine.jaw);
      for (int s = 0; s < 2; ++s)
        {
          const Wing& w = wing_rig.wings[s];
          add(w.arm);
          for (int f = 0; f < NUM_FINGERS; ++f) add(w.fingers[f]);
        }
      for (int s = 0; s < 2; ++s) add(leg_rig.legs[s].chain);
      return j;
    }

    // raw joint angles: no sign conventions to undo, set_rotation clamps to the limits
    void visit_joint(StateStream& s, HNode* n)
    {
      float x = n->get_rx(), y = n->get_ry();
      s.num(x);
      s.num(y);
      n->set_rotation(x, y, n->get_rz());
    }

    void visit_camera(StateStream& s)
    {
      bool fc = follow_cam;
      s.flag(fc);
      follow_cam = fc;
      s.num(c_yaw);  s.num(c_pitch);  s.num(c_dist);
      s.num(f_yaw);  s.num(f_pitch);  s.num(f_dist);
    }

    size_t heading_field = 0;                          // index of dragon_heading in a captured vector

    void visit_scene(StateStream& s)
    {
      s.num(dragon_pos.x);
      s.num(dragon_pos.y);
      s.num(dragon_pos.z);

      if (!s.is_reading()) heading_field = s.position();
      s.num(dragon_heading);

      std::vector<HNode*> joints = all_joints();
      for (HNode* n : joints) visit_joint(s, n);

      visit_camera(s);
    }

    struct Keyframe
    {
      int time;
      std::vector<float> values;
    };

    std::vector<Keyframe> keyframes;
    std::vector<char> step_mask;                       // used by interpolation in 4b-2
    size_t preview_index = 0;

    void capture(std::vector<float>& values)
    {
      values.clear();
      step_mask.clear();
      StateStream s(values, &step_mask, false);
      visit_scene(s);
    }

    void apply(std::vector<float>& values)
    {
      StateStream s(values, NULL, true);
      visit_scene(s);
    }

    // last line of the file: its frame number and values (frame -STEP if the file is empty or missing)
    int last_saved(std::vector<float>& values)
    {
      std::ifstream in(KEYFRAME_FILE);
      std::string line;
      int last = -KEYFRAME_STEP;
      values.clear();
      while (std::getline(in, line))
        {
          std::istringstream ls(line);
          int t;
          if (!(ls >> t)) continue;
          last = t;
          values.clear();
          float v;
          while (ls >> v) values.push_back(v);
        }
      return last;
    }
  }

  void keyframe_save()
  {
    std::vector<float> values;
    capture(values);

    std::vector<float> previous;
    int time = last_saved(previous) + KEYFRAME_STEP;
    if (previous.size() == values.size())
      {
        // store the heading unwrapped against the previous keyframe: a 20 degree turn stays +20, never -340
        float& h = values[heading_field];
        h += 360.0f * roundf((previous[heading_field] - h) / 360.0f);
      }

    std::ofstream out(KEYFRAME_FILE, std::ios::app);
    out << time;
    for (size_t k = 0; k < values.size(); ++k)
      {
        char buf[32];
        snprintf(buf, sizeof buf, " %.4f", values[k]);
        out << buf;
      }
    out << "\n";
    std::cout << "Saved keyframe at frame " << time << " to " << KEYFRAME_FILE
              << " (" << values.size() << " values)" << std::endl;
  }

  void keyframe_load()
  {
    std::vector<float> probe;
    capture(probe);
    const size_t fields = probe.size();                // how many values a keyframe must have

    std::ifstream in(KEYFRAME_FILE);
    if (!in) { std::cout << "Could not open " << KEYFRAME_FILE << std::endl; return; }

    std::vector<Keyframe> loaded;
    std::string line;
    int line_no = 0;
    while (std::getline(in, line))
      {
        ++line_no;
        std::istringstream ls(line);
        Keyframe k;
        if (!(ls >> k.time)) continue;

        float v;
        while (ls >> v) k.values.push_back(v);
        if (k.values.size() != fields)
          {
            std::cout << KEYFRAME_FILE << " line " << line_no << ": expected " << fields
                      << " values, found " << k.values.size() << std::endl;
            return;
          }
        if (!loaded.empty() && k.time <= loaded.back().time)
          {
            std::cout << KEYFRAME_FILE << " line " << line_no << ": timestamps must increase" << std::endl;
            return;
          }
        loaded.push_back(k);
      }

    keyframes = loaded;
    preview_index = 0;
    std::cout << "Loaded " << keyframes.size() << " keyframes from " << KEYFRAME_FILE << std::endl;
  }

  void keyframe_preview_next()
  {
    if (keyframes.empty()) { std::cout << "No keyframes loaded: press L first" << std::endl; return; }
    
    Keyframe& k = keyframes[preview_index];
    std::vector<float> v = k.values;
    apply(v);
    idle_on = false;                                   // the idle would overwrite the applied pose
    cam_snap = true;                                   // the follow camera jumps instead of gliding
    std::cout << "Keyframe " << preview_index << " (frame " << k.time << ")" << std::endl;
    preview_index = (preview_index + 1) % keyframes.size();
  }
}