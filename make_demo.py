# Generates keyframes.txt: frame + 104 values per line, in the visit order of keyframes.cpp
import sys

FRAMES   = [0, 45, 90, 135, 180, 225, 270, 315]
POS      = [(0,30,0), (20,45,100), (90,60,190), (170,55,260), (260,45,300), (340,50,260), (380,40,170), (370,35,60)]
BREATH   = [0, 0, 0, 0, 1, 1, 0, 0]
CAM_SWING= [0, 0, 15, 30, 40, 25, 10, 0]
SWAY     = [ 1, -1,  1, -1,  1, -1,  1, -1]

def pose(i):
    s = SWAY[i]
    v = []
    v += list(POS[i])                      # dragon_pos (3)
    v += [0.0]                             # dragon_heading (1): auto flight overrides it
    # joints: raw (rx, ry) pairs, in the order of all_joints()
    def joint(rx=0.0, ry=0.0): v.extend([rx, ry])
    joint()                                # chest
    for _ in range(5): joint(3.0, 6.0 * s)         # neck (5)
    for _ in range(8): joint(-2.0, -8.0 * s)       # tail (8)
    joint(10.0 * BREATH[i], 0.0)           # head: dips while breathing
    joint()                                # jaw (the breath opens it)
    for _ in range(22): joint()            # both wings at rest (arm 3 + fingers 8, twice): the flap adds the beat
    for _ in range(2):                     # both legs tucked: hip, knee, ankle, toes
        joint(25.0); joint(30.0); joint(20.0); joint(30.0)
    # camera: follow_cam flag, c_yaw, c_pitch, c_dist, f_yaw, f_pitch, f_dist
    v += [1.0, 270.0, 15.0, 130.0, float(CAM_SWING[i]), 15.0, 110.0]
    v += [float(BREATH[i])]                # breath (the 104th value)
    assert len(v) == 104, len(v)
    return v

with open("keyframes.txt", "w") as f:
    for i, fr in enumerate(FRAMES):
        f.write(str(fr) + "".join(" %.4f" % x for x in pose(i)) + "\n")
print("wrote keyframes.txt:", len(FRAMES), "keyframes")