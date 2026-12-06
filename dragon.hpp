#ifndef _DRAGON_HPP_
#define _DRAGON_HPP_

#define ESCAPE 27
#define DELETE 127

#include <vector>
#include "gl_framework.hpp"
#include "shader_util.hpp"
#include "glm/vec3.hpp"
#include "glm/vec4.hpp"
#include "glm/mat4x4.hpp"
#include "glm/gtc/matrix_transform.hpp"
#include "glm/gtc/type_ptr.hpp"
#include "shapes.hpp"
#include "hierarchy_node.hpp"
#include "spine.hpp"
#include "wing.hpp"
#include "membrane.hpp"
#include "leg.hpp"
#include "body.hpp"
#include "particles.hpp"
#include "sky.hpp"

// attribute and uniform locations
GLuint vPosition, vColor, vNormal, texCoord;
GLuint uModelViewProjectMatrix, uNormalMatrix, uShowNormals, uFogColor;
GLuint uKeyDir, uKeyColor, uFillDir, uFillColor, uSkyAmbient, uGroundAmbient;
GLuint uModelMatrix, uEyePos, uSpecular;
GLuint uUseTexture, uTexture;
GLuint uBumpScale;                 // with the other uniform locations
GLuint vBoneIdx, vBoneWgt, uSkinned;
GLuint uTriplanar;
GLuint uTranslucency;
GLuint uFirePos, uFireColor, uFireRange;
GLuint uBodyStop, uPale, uRim;
GLuint uBone, uTint, uEyeBlue;
GLuint uSunDir, uSunGlow;

glm::mat4 view_matrix;
glm::mat4 projection_matrix;

// orbit camera: looks at c_target from distance c_dist (degrees for the angles)
// yaw 270 = side view with the head on the right of the screen
GLfloat c_yaw = 270.0f, c_pitch = 15.0f, c_dist = 130.0f;
glm::vec3 c_target(0.0f, 0.0f, 0.0f);

bool wireframe = false;
int win_width = 1024, win_height = 768;
bool show_normals = false;

bool bump_on = true;
const float BUMP_SCALE = 0.4f;    // relief height in world units (scale pitch is about 2)

// the spine: pelvis root + torso/neck/tail chains
drg::Spine spine;
drg::WingRig wing_rig;
drg::Membrane membrane;
bool show_membrane = true;
bool flap_on = false;                   // V toggles the procedural wing flap
drg::LegRig leg_rig;
bool four_legs = false;                 // ./dragon dragon builds the foreleg pair too

const float GROUND_Y = -18.0f;       // height of the feet; tune against the legs
drg::HNode* ground = NULL;

glm::vec3 SKY_COLOR(0.55f, 0.68f, 0.85f);   // clear colour and fog colour
glm::vec3 sky_horizon(0.85f, 0.50f, 0.30f), sky_zenith(0.30f, 0.25f, 0.40f);   // current sky colours (set by update_palette)
drg::Sky sky;

// dragon pose in the world (stage 4 will drive these from the flight path)
glm::vec3 dragon_pos(0.0f);
float dragon_heading = 0.0f;            // degrees about +Y; 0 faces +Z
float dragon_roll = 0.0f;               // degrees about the body axis (+Z); set by auto flight (negative = left wing down)
float dragon_pitch = 0.0f;              // degrees about the body's X axis; negative = nose up (from the path's climb angle)

drg::Skin skin;       // smooth body skin
bool show_skin = true;
bool show_cones = false;       // the old cone rig, including wings and legs (they hang off it)

// follow camera (C toggles); f_yaw is relative to "directly behind"
bool follow_cam = false;
GLfloat f_yaw = 0.0f, f_pitch = 15.0f, f_dist = 110.0f;
glm::vec3 cam_eye(0.0f);
bool cam_snap = true;                   // jump to the wanted eye on the next frame
float frame_dt = 0.0f;

const float MOVE_SPEED = 40.0f;         // units per second
const float TURN_SPEED = 60.0f;         // degrees per second
const float LOOK_AHEAD = 15.0f;         // pivot ahead of the pelvis, along the body
const float FOLLOW_RATE = 3.0f;         // k in the smoothing formula

// lighting rig (world space; directions point TOWARD the light)
glm::vec3 key_dir(-0.5f, 1.0f, 0.4f),   key_color(0.75f, 0.72f, 0.65f);
glm::vec3 fill_dir(0.6f, 0.2f, -0.5f),  fill_color(0.18f, 0.22f, 0.30f);
glm::vec3 sky_ambient(0.30f, 0.34f, 0.42f), ground_ambient(0.14f, 0.12f, 0.10f);

// day <-> dusk (D toggles; the lighting values above are blended from these presets every frame)
struct Mood { glm::vec3 key, sky_amb, ground_amb, sky; };
const Mood MOOD_DAY  = { glm::vec3(0.75f, 0.72f, 0.65f), glm::vec3(0.30f, 0.34f, 0.42f),
                         glm::vec3(0.14f, 0.12f, 0.10f), glm::vec3(0.55f, 0.68f, 0.85f) };
const Mood MOOD_DUSK = { glm::vec3(0.35f, 0.33f, 0.40f), glm::vec3(0.14f, 0.15f, 0.22f),
                         glm::vec3(0.07f, 0.06f, 0.06f), glm::vec3(0.25f, 0.28f, 0.42f) };
float mood = 0.0f;                      // 0 = day, 1 = dusk (current blend)
float mood_target = 0.0f;
const float MOOD_RATE = 1.0f;           // blend units per second: a full fade takes 1 s

// body palettes: 5 gradient stops (tail tip .. head; positions are fixed in fshader.glsl), belly colour, rim light colour,
// wing membrane colours (two alternating panel shades), keratin colour (horns, toes, spikes), ground colour, eye hue (0 gold, 1 icy blue)
// ... plus the sky: horizon (also the fog colour) and zenith colours for [0] day and [1] dusk, and the sun glow colour
struct Palette { glm::vec3 stop[5], pale, rim, membrane_a, membrane_b, bone, ground; float eye_blue;
                 glm::vec3 horizon[2], zenith[2], glow; };
const Palette PALETTE_EMBER = { { glm::vec3(0.55f, 0.20f, 0.06f), glm::vec3(0.40f, 0.12f, 0.06f), glm::vec3(0.28f, 0.07f, 0.05f),
                                  glm::vec3(0.30f, 0.08f, 0.06f), glm::vec3(0.42f, 0.13f, 0.07f) },
                                glm::vec3(0.85f, 0.42f, 0.14f), glm::vec3(0.90f, 0.40f, 0.12f),
                                glm::vec3(0.95f, 0.40f, 0.12f), glm::vec3(0.80f, 0.28f, 0.08f),
                                glm::vec3(0.80f, 0.55f, 0.32f), glm::vec3(0.34f, 0.20f, 0.14f), 0.0f,
                                { glm::vec3(0.85f, 0.50f, 0.30f), glm::vec3(0.45f, 0.18f, 0.12f) },
                                { glm::vec3(0.30f, 0.25f, 0.40f), glm::vec3(0.08f, 0.07f, 0.15f) },
                                glm::vec3(1.00f, 0.60f, 0.25f) };
const Palette PALETTE_AZURE = { { glm::vec3(0.12f, 0.50f, 0.68f), glm::vec3(0.08f, 0.34f, 0.58f), glm::vec3(0.05f, 0.18f, 0.42f),
                                  glm::vec3(0.04f, 0.12f, 0.36f), glm::vec3(0.10f, 0.30f, 0.55f) },
                                glm::vec3(0.70f, 0.88f, 0.92f), glm::vec3(0.35f, 0.65f, 0.95f),
                                glm::vec3(0.30f, 0.60f, 0.85f), glm::vec3(0.18f, 0.45f, 0.75f),
                                glm::vec3(0.90f, 0.88f, 0.75f), glm::vec3(0.20f, 0.34f, 0.36f), 1.0f,
                                { glm::vec3(0.65f, 0.80f, 0.92f), glm::vec3(0.25f, 0.32f, 0.50f) },
                                { glm::vec3(0.25f, 0.45f, 0.80f), glm::vec3(0.05f, 0.08f, 0.20f) },
                                glm::vec3(0.70f, 0.85f, 1.00f) };
                                
Palette palette = PALETTE_EMBER;        // current blend (rebuilt every frame by update_palette)
float palette_blend = 0.0f;             // 0 = ember, 1 = azure
float palette_target = 0.0f;            // A toggles
const float PALETTE_RATE = 1.0f;        // blend units per second

bool fill_on = true;

bool idle_on = false;                    // T toggles the idle spine wave
float anim_time = 0.0f;                 // seconds; the single animation clock

drg::FireBreath fire;
float breath = 0.0f;                    // 0..1: how hard the dragon breathes (keyframed; Q ramps it in free mode)
const float BREATH_ATTACK = 6.0f, BREATH_RELEASE = 3.0f;   // per second, free mode
const float JAW_OPEN_BREATH = 28.0f;    // degrees of jaw opening at full breath (the jaw limit is 40)
const glm::vec3 LIP_UPPER(0.0f, -0.41f, 8.4f);    // head frame: underside of the snout at the tip
const glm::vec3 JAW_TIP(0.0f, 0.08f, 6.5f);       // jaw frame (origin at the hinge): top of the lower jaw at its tip
float fire_clock = 0.0f;                // seconds; drives the flicker (reset when an animation starts)
const float FIRE_LIGHT_GAIN = 2.2f;     // light strength at full intensity
const float FIRE_LIGHT_RANGE = 110.0f;  // units
const float FIRE_LIGHT_AHEAD = 18.0f;   // units along the jet from the mouth: the centre of the flame

#endif