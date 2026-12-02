#ifndef _KEYFRAMES_HPP_
#define _KEYFRAMES_HPP_

namespace drg
{
  const int KEYFRAME_FPS = 30;
  const int KEYFRAME_STEP = 10;                       // frames between consecutive saved keyframes
  const char* const KEYFRAME_FILE = "keyframes.txt";

  void keyframe_save();                               // append the current pose
  void keyframe_load();                               // read and validate the file
  void keyframe_preview_next();                       // apply the next loaded keyframe (temporary, replaced by playback on P)
}

#endif