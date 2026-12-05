# Generates keyframes.txt for the hero pose: frame + 104 values per line, in the visit order of keyframes.cpp
FRAMES = [0, 45, 90, 135, 180, 225]
K      = [0.2, 0.6, 1.0, 1.0, 0.6, 0.2]          # weight of the S on each keyframe
BREATH = [0, 0, 0, 1, 1, 0]
MOOD   = [0.0, 0.3, 0.8, 1.0, 1.0, 0.6]          # 0 day .. 1 dusk: the fire hold happens at dusk
PAL    = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0]          # 0 ember .. 1 azure
POS    = [(0,30,0), (0,34,60), (10,40,120), (30,44,170), (70,44,210), (120,40,230)]
CAM    = [(0,15,110), (15,15,105), (35,12,95), (40,10,85), (30,12,95), (0,15,110)]   # f_yaw, f_pitch, f_dist

NECK_PITCH = [-14, -14, -4, 14, 20]              # cumulative: -14 -28 -32 -18 +2   (vertical S)
NECK_YAW   = [8, 8, -8, -8, -4]                  # cumulative: 8 16 8 0 -4          (sideways S)
TAIL_YAW   = [-10, -10, -10, 0, 12, 14, 14, 10]  # cumulative: -10 -20 -30 -30 -18 -4 10 20
TAIL_PITCH = [0, 0, 2, 2, 3, 3, 4, 4]            # tip lifts a little

def pose(i):
    k, b = K[i], BREATH[i]
    v = list(POS[i]) + [0.0]                     # dragon_pos (3), heading (1): auto flight overrides it
    def joint(rx=0.0, ry=0.0): v.extend([rx, ry])
    joint(-4.0 * k)                              # chest lifts
    for j in range(5): joint(k * NECK_PITCH[j], k * NECK_YAW[j])
    for j in range(8): joint(k * TAIL_PITCH[j], k * TAIL_YAW[j])
    joint(8.0 * k + 8.0 * b)                     # head: dips more while breathing
    joint()                                      # jaw: the breath opens it
    for _ in range(2):                           # wings: shoulder raised, everything else at rest
        joint(-22.0 * k); joint(); joint()
        for _ in range(8): joint()
    for _ in range(2):                           # legs tucked: hip, knee, ankle, toes
        joint(25.0); joint(30.0); joint(20.0); joint(30.0)
    v += [1.0, 270.0, 15.0, 130.0, float(CAM[i][0]), float(CAM[i][1]), float(CAM[i][2])]   # camera
    v += [float(b), MOOD[i], PAL[i]]             # breath, mood, palette (appended last, in this order)
    assert len(v) == 106, len(v)
    return v

with open("keyframes.txt", "w") as f:
    for i, fr in enumerate(FRAMES):
        f.write(str(fr) + "".join(" %.4f" % x for x in pose(i)) + "\n")
print("wrote keyframes.txt:", len(FRAMES), "keyframes")