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
#include <sys/stat.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#include <algorithm>

extern drg::Spine spine;
extern drg::WingRig wing_rig;
extern drg::LegRig leg_rig;
extern glm::vec3 dragon_pos;
extern float dragon_heading, dragon_roll;
extern bool follow_cam, cam_snap, idle_on;
extern GLfloat c_yaw, c_pitch, c_dist, f_yaw, f_pitch, f_dist;
extern int win_width, win_height;
extern float dragon_pitch;
extern float breath;
extern float mood, mood_target, palette_blend, palette_target;

namespace drg
{
  namespace
  {
    // the dragon build (four legs) has 16 more values per keyframe, so it keeps its own file
    const char* file_name() { return leg_rig.count == 4 ? KEYFRAME_FILE_DRAGON : KEYFRAME_FILE_WYVERN; }
    const size_t FORE_VALUES = 16;                      // 2 forelegs x 4 joints x (rx, ry)
    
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
      float b = breath;                                 // appended values keep old indices: new ones go at the END
      s.num(b);
      breath = glm::clamp(b, 0.0f, 1.0f);
      float m = mood, p = palette_blend;                // the look: appended after breath
      s.num(m);
      s.num(p);
      if (s.is_reading())                               // not when saving: that would cancel a fade in progress
        {
          mood = mood_target = glm::clamp(m, 0.0f, 1.0f);
          palette_blend = palette_target = glm::clamp(p, 0.0f, 1.0f);
        }

      if (leg_rig.count == 4)                           // the dragon build: forelegs (+X then -X, hip..toes), appended LAST
        for (int l = 2; l < 4; ++l)
          for (HNode* n : leg_rig.legs[l].chain.joints) visit_joint(s, n);
    }

    struct Keyframe
    {
      int time;
      std::vector<float> values;
    };

    std::vector<Keyframe> keyframes;
    std::vector<char> step_mask;                       // used by interpolation in 4b-2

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
      std::ifstream in(file_name());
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

    bool smooth_on = true;                             // Y toggles Catmull-Rom / linear

    // slope (value per frame) of field k at keyframe j: chord through the neighbours (Catmull-Rom, correct for uneven spacing)
    float tangent(size_t j, size_t k)
    {
      const size_t n = keyframes.size();
      if (j == 0 || j + 1 == n) return 0.0f;                              // ease in / ease out

      const Keyframe &p = keyframes[j - 1], &c = keyframes[j], &q = keyframes[j + 1];
      float left  = (c.values[k] - p.values[k]) / (float)(c.time - p.time);
      float right = (q.values[k] - c.values[k]) / (float)(q.time - c.time);
      if (k >= 3 && left * right <= 0.0f) return 0.0f;                    // peak or valley: no overshoot (joints only; positions use plain Catmull-Rom)
      return (q.values[k] - p.values[k]) / (float)(q.time - p.time);
    }

    // cubic Hermite on [a, b] at s in [0, 1]; h = frames in the segment; ma, mb in value per frame
    float hermite(float pa, float ma, float pb, float mb, float h, float s)
    {
      float s2 = s * s, s3 = s2 * s;
      return (2.0f * s3 - 3.0f * s2 + 1.0f) * pa + (s3 - 2.0f * s2 + s) * h * ma
           + (-2.0f * s3 + 3.0f * s2) * pb       + (s3 - s2) * h * mb;
    }

    // derivative of hermite() with respect to the frame number (value per frame)
    float hermite_d(float pa, float ma, float pb, float mb, float h, float s)
    {
      float s2 = s * s;
      return ((6.0f * s2 - 6.0f * s) * pa + (3.0f * s2 - 4.0f * s + 1.0f) * h * ma
            + (-6.0f * s2 + 6.0f * s) * pb + (3.0f * s2 - 2.0f * s) * h * mb) / h;
    }

    // ---- auto flight: heading and bank from the path ----
    const int   POS_FIELD   = 0;          // dragon_pos is the first three values (visit_scene order)
    const float BANK_WINDOW = 6.0f;       // frames each side used to measure the turn rate
    const float BANK_G      = 100.0f;     // effective gravity (units/s^2): tan(bank) = v * omega / G; lower = more lean
    const float MAX_BANK    = 45.0f;      // degrees
    bool auto_flight = true;

    float wrap_180(float deg) { return deg - 360.0f * floorf((deg + 180.0f) / 360.0f); }

    size_t segment_of(float f)
    {
      size_t i = 0;
      while (i + 2 < keyframes.size() && f >= keyframes[i + 1].time) ++i;
      return i;
    }

    // velocity of dragon_pos at frame f, in units per frame (zero with a single keyframe)
    glm::vec3 path_velocity(float f)
    {
      if (keyframes.size() < 2) return glm::vec3(0.0f);
      f = glm::clamp(f, (float)keyframes.front().time, (float)keyframes.back().time);

      size_t i = segment_of(f);
      const Keyframe &a = keyframes[i], &b = keyframes[i + 1];
      float h = (float)(b.time - a.time);
      float s = glm::clamp((f - a.time) / h, 0.0f, 1.0f);

      glm::vec3 v;
      for (int c = 0; c < 3; ++c)
        {
          size_t k = POS_FIELD + c;
          v[c] = smooth_on ? hermite_d(a.values[k], tangent(i, k), b.values[k], tangent(i + 1, k), h, s)
                           : (b.values[k] - a.values[k]) / h;
        }
      return v;
    }

    // direction of travel as a heading in degrees; 'fallback' where the dragon is not moving
    float heading_at(float f, float fallback)
    {
      if (keyframes.size() < 2) return fallback;
      glm::vec3 v = path_velocity(f);
      glm::vec2 d(v.x, v.z);

      if (glm::length(d) < 1e-3f)                       // zero-speed end of a segment: use the chord instead
        {
          f = glm::clamp(f, (float)keyframes.front().time, (float)keyframes.back().time);
          size_t i = segment_of(f);
          const Keyframe &a = keyframes[i], &b = keyframes[i + 1];
          d = glm::vec2(b.values[POS_FIELD] - a.values[POS_FIELD], b.values[POS_FIELD + 2] - a.values[POS_FIELD + 2]);
        }
      if (glm::length(d) < 1e-3f) return fallback;
      return glm::degrees(atan2f(d.x, d.y));            // forward = (sin h, 0, cos h)
    }

    // bank angle for a coordinated turn: tan(phi) = v * omega / g; negative roll = left wing down = left turn
    float bank_roll(float f, float fallback)
    {
      float fa = std::max((float)keyframes.front().time, f - BANK_WINDOW);
      float fb = std::min((float)keyframes.back().time,  f + BANK_WINDOW);
      if (fb - fa < 1e-3f) return 0.0f;

      float dh = wrap_180(heading_at(fb, fallback) - heading_at(fa, fallback));       // degrees over the window
      float omega = glm::radians(dh) / (fb - fa) * (float)KEYFRAME_FPS;               // rad/s
      glm::vec3 v = path_velocity(f);
      float speed = glm::length(glm::vec2(v.x, v.z)) * (float)KEYFRAME_FPS;           // units/s

      float phi = glm::degrees(atanf(speed * omega / BANK_G));
      return -glm::clamp(phi, -MAX_BANK, MAX_BANK);
    }

    // ---- climb: body pitch and flap coupling ----
    const float PITCH_EPS = 0.5f;         // units/frame: keeps the climb angle sane when almost still
    const float MAX_PITCH = 30.0f;        // degrees
    const float CLIMB_REF = 40.0f;        // effort = 0.5 + climb / CLIMB_REF: +20 deg is full effort, -20 deg is a glide
    const float HZ_LOW = 0.5f, HZ_HIGH = 1.1f;
    const float AMP_GLIDE = 0.15f;

    float climb_deg(float f)
    {
      glm::vec3 v = path_velocity(f);
      return glm::degrees(atan2f(v.y, glm::length(glm::vec2(v.x, v.z)) + PITCH_EPS));
    }

    float flap_effort(float f) { return glm::clamp(0.5f + climb_deg(f) / CLIMB_REF, 0.0f, 1.0f); }

    // phase = integral of 2 pi hz(f') df' / FPS from the first frame to f (midpoint rule, 1-frame steps)
    float flap_phase_at(float f)
    {
      float phase = 0.0f;
      for (float k = (float)keyframes.front().time; k < f; k += 1.0f)
        {
          float step = std::min(1.0f, f - k);
          float hz = glm::mix(HZ_LOW, HZ_HIGH, flap_effort(k + 0.5f * step));
          phase += 6.2831853f * hz * step / (float)KEYFRAME_FPS;
        }
      return phase;
    }

    void apply_flight(float f)
    {
      float keyed = dragon_heading;                      // the interpolated keyframe value, used only where the path is still
      dragon_heading = heading_at(f, keyed);
      dragon_roll = bank_roll(f, keyed);
      dragon_pitch = -glm::clamp(climb_deg(f), -MAX_PITCH, MAX_PITCH);
    }

    float cur_frame = 0.0f;                            // frame number most recently applied by apply_at

    // pose at a (fractional) frame number: linear blend of the two surrounding keyframes
    void apply_at(float f)
    {
      cur_frame = f;
      size_t i = segment_of(f);

      const Keyframe& a = keyframes[i];
      if (keyframes.size() == 1)
        {
          std::vector<float> v = a.values;
          apply(v);
          return;
        }
      const Keyframe& b = keyframes[i + 1];

      float u = glm::clamp((f - a.time) / (float)(b.time - a.time), 0.0f, 1.0f);
      std::vector<float> v(a.values.size());
      const float h = (float)(b.time - a.time);
      for (size_t k = 0; k < v.size(); ++k)
        {
          if (step_mask[k])          v[k] = (u < 1.0f) ? a.values[k] : b.values[k];
          else if (smooth_on)        v[k] = hermite(a.values[k], tangent(i, k), b.values[k], tangent(i + 1, k), h, u);
          else                       v[k] = a.values[k] + (b.values[k] - a.values[k]) * u;
        }
      apply(v);
      if (auto_flight) apply_flight(f);
    }

    // ---- the animation clock ----
    enum Mode { IDLE, PLAYING, RECORDING };
    Mode mode = IDLE;
    double play_start = 0.0;
    int record_count = 0;
    int rec_w = 0, rec_h = 0;                          // framebuffer size when the recording started
    bool start_pending = false;                        // the clock starts on the first update after P

    int first_time() { return keyframes.front().time; }
    int last_time()  { return keyframes.back().time; }

    int record_total() { return (last_time() - first_time()) * RECORD_FPS / KEYFRAME_FPS + 1; }   // output frames of a recording

    bool have_keyframes()
    {
      if (!keyframes.empty()) return true;
      std::cout << "No keyframes loaded: press L first" << std::endl;
      return false;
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

    std::ofstream out(file_name(), std::ios::app);
    out << time;
    for (size_t k = 0; k < values.size(); ++k)
      {
        char buf[32];
        snprintf(buf, sizeof buf, " %.4f", values[k]);
        out << buf;
      }
    out << "\n";
    std::cout << "Saved keyframe at frame " << time << " to " << file_name()
              << " (" << values.size() << " values)" << std::endl;
  }

  void keyframe_load()
  {
    std::vector<float> probe;
    capture(probe);
    const size_t fields = probe.size();                // how many values a keyframe must have
    const size_t fore = (leg_rig.count == 4) ? FORE_VALUES : 0;
    const size_t wyvern_fields = fields - fore;        // the older layouts below are all wyvern layouts

    const char* file = file_name();
    std::ifstream in(file);
    if (!in) { std::cout << "Could not open " << file << std::endl; return; }

    std::vector<Keyframe> loaded;
    std::string line;
    int line_no = 0, padded = 0;
    while (std::getline(in, line))
      {
        ++line_no;
        std::istringstream ls(line);
        Keyframe k;
        if (!(ls >> k.time)) continue;

        float v;
        while (ls >> v) k.values.push_back(v);
        if (k.values.size() + 3 == wyvern_fields) k.values.push_back(0.0f);    // saved before breath existed: no breath
        if (k.values.size() + 2 == wyvern_fields) { k.values.push_back(0.0f); k.values.push_back(0.0f); }   // before the look was keyed: day, ember
        if (fore > 0 && k.values.size() == wyvern_fields)                      // a wyvern line in a dragon run: forelegs at rest
          {
            k.values.insert(k.values.end(), fore, 0.0f);
            ++padded;
          }
        if (k.values.size() != fields)
          {
            std::cout << file << " line " << line_no << ": expected " << fields
                      << " values, found " << k.values.size() << std::endl;
            return;
          }
        if (!loaded.empty() && k.time <= loaded.back().time)
          {
            std::cout << file << " line " << line_no << ": timestamps must increase" << std::endl;
            return;
          }
        loaded.push_back(k);
      }

    keyframes = loaded;
    std::cout << "Loaded " << keyframes.size() << " keyframes from " << file << std::endl;
    if (padded > 0)
      std::cout << "  " << padded << " of them had no foreleg values: forelegs held at the rest pose" << std::endl;
  }

  void keyframe_play()
  {
    if (mode != IDLE)
      {
        mode = IDLE;
        std::cout << "Playback stopped" << std::endl;
        return;
      }
    if (!have_keyframes()) return;

    idle_on = false;
    cam_snap = true;
    dragon_roll = dragon_pitch = 0.0f;
    mode = PLAYING;
    start_pending = true;
    std::cout << "Playing " << keyframes.size() << " keyframes at " << KEYFRAME_FPS << " fps" << std::endl;
  }

  void keyframe_record()
  {
    if (mode != IDLE) return;
    if (!have_keyframes()) return;

    mkdir("frames", 0755);

    // remove the frames of an earlier, longer recording: ffmpeg would append them to the video
    char old_name[64];
    for (int i = 0; ; ++i)
      {
        snprintf(old_name, sizeof old_name, "frames/frame-%05d.png", i);
        if (std::remove(old_name) != 0) break;
      }

    rec_w = win_width;
    rec_h = win_height;
    idle_on = false;
    cam_snap = true;
    dragon_roll = dragon_pitch = 0.0f;
    record_count = 0;
    mode = RECORDING;
    std::cout << "Recording " << record_total() << " frames at "
              << rec_w << "x" << rec_h << " to frames/" << std::endl;
  }

  bool keyframe_active()    { return mode != IDLE; }
  bool keyframe_recording() { return mode == RECORDING; }

  void keyframe_update(double now)
  {
    if (mode == PLAYING)
      {
        if (start_pending) { play_start = now; start_pending = false; }

        float frame = (float)first_time() + (float)((now - play_start) * KEYFRAME_FPS);   // fractional: no 30 Hz stepping
        if (frame >= (float)last_time())
          {
            apply_at((float)last_time());
            mode = IDLE;
            dragon_roll = dragon_pitch = 0.0f;
            std::cout << "Playback finished" << std::endl;
          }
        else apply_at(frame);
      }
    else if (mode == RECORDING)
      apply_at((float)first_time() + (float)record_count * (float)KEYFRAME_FPS / (float)RECORD_FPS);
  }

  void keyframe_after_render()
  {
    if (mode != RECORDING) return;

    if (win_width != rec_w || win_height != rec_h)     // a resize would give frames of different sizes
      {
        mode = IDLE;
        dragon_roll = dragon_pitch = 0.0f;
        std::cout << "Recording aborted: the window was resized (started at " << rec_w << "x" << rec_h << ")" << std::endl;
        return;
      }

    std::vector<unsigned char> pixels((size_t)rec_w * rec_h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, rec_w, rec_h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    char name[64];
    snprintf(name, sizeof name, "frames/frame-%05d.png", record_count);
    stbi_flip_vertically_on_write(1);
    stbi_write_png(name, rec_w, rec_h, 3, pixels.data(), rec_w * 3);

    ++record_count;
    int total = record_total();
    if (record_count % 30 == 0 && record_count < total)
      std::cout << "  " << record_count << " / " << total << std::endl;

    if (record_count >= total)
      {
        mode = IDLE;
        dragon_roll = dragon_pitch = 0.0f;
        std::cout << "Recorded " << record_count << " frames. Build the video with: make video" << std::endl;
      }
  }

  void keyframe_toggle_smooth()
  {
    smooth_on = !smooth_on;
    std::cout << "Interpolation: " << (smooth_on ? "Catmull-Rom (smooth)" : "linear") << std::endl;
  }

  void keyframe_toggle_auto_flight()
  {
    auto_flight = !auto_flight;
    if (!auto_flight) dragon_roll = 0.0f;
    std::cout << "Auto flight (heading + bank from the path): " << (auto_flight ? "ON" : "OFF") << std::endl;
  }

  float keyframe_seconds()
  {
    if (keyframes.empty()) return 0.0f;
    return (cur_frame - (float)keyframes.front().time) / (float)KEYFRAME_FPS;
  }

  void keyframe_flap_state(float& phase, float& amp)
  {
    if (keyframes.empty()) { phase = 0.0f; amp = 1.0f; return; }
    phase = flap_phase_at(cur_frame);
    amp = glm::mix(AMP_GLIDE, 1.0f, sqrtf(flap_effort(cur_frame)));
  }
}