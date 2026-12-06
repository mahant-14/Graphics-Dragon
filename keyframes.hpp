#ifndef _KEYFRAMES_HPP_
#define _KEYFRAMES_HPP_

namespace drg
{
  const int KEYFRAME_FPS = 30;
  const int KEYFRAME_STEP = 10;                       // frames between consecutive saved keyframes
  const int RECORD_FPS = 60;                          // output frames per second; KEYFRAME_FPS stays the unit of keyframe numbers
  const char* const KEYFRAME_FILE_WYVERN = "keyframes.txt";
  const char* const KEYFRAME_FILE_DRAGON = "keyframes_dragon.txt";   // four legs: 16 more values per keyframe

  void keyframe_save();                               // append the current pose
  void keyframe_load();                               // read and validate the file
  void keyframe_play();                               // start playback (stops it if already running)
  void keyframe_record();                             // render every frame of the loaded range to frames/

  bool keyframe_active();                             // true while playing or recording
  bool keyframe_recording();

  void keyframe_update(double now);                   // call at the start of each frame
  void keyframe_after_render();                       // call after drawing, before the buffer swap

  void keyframe_toggle_smooth();                      // Catmull-Rom <-> linear interpolation
  void keyframe_toggle_auto_flight();                 // heading and bank from the path <-> keyed heading

  float keyframe_seconds();                           // time since the first keyframe, from the frame being shown (the flap clock)
  void keyframe_flap_state(float& phase, float& amp); // flap phase (radians) and amplitude scale at the frame being shown
}

#endif