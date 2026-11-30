# VOXSHIMMER - where everything on the faceplate sits.
#
# Logical pixels, origin top left, y downwards: the same numbers as Source/UI/Layout.h.
# The Blender scene is built from these, so the rendered faceplate and the controls the
# plug-in draws on top of it always line up. Change a number here, change it there, render.

W, H = 1280, 820

# (x, y, width, height)
LEFT_CARD   = (14, 68, 232, 258)
SCREEN      = (258, 68, 764, 258)        # outer edge of the display bezel
SCREEN_RIM  = 10                         # width of the bezel
RIGHT_CARD  = (1034, 68, 232, 258)
MAIN_CARD   = (14, 338, 1252, 164)
DETAIL_CARD = (14, 560, 1252, 246)
PRESET      = (430, 10, 420, 40)         # the preset window in the top bar
PRESET_RIM  = 4
MORPH       = (1050, 100, 200, 124)      # the MORPH pad in the right card
MORPH_RIM   = 6

CARD_RADIUS = 18

# ---- the ten main controls: centres along the main card
MAIN_Y = 404
MAIN_X = [MAIN_CARD[0] + MAIN_CARD[2] / 10.0 * (i + 0.5) for i in range(10)]
MAIN_KNOB_R = 33          # radius of the dial
MAIN_RING_OUT = 50        # the lit ring around it
MAIN_RING_IN = 38
FREEZE_INDEX = 8          # this one is a key, not a dial
FREEZE_R = 30

# ---- dials that are part of the faceplate: (centre x, centre y, radius)
LEFT_KNOBS = [
    (62, 152, 20),        # INPUT
    (130, 148, 27),       # MIX
    (198, 152, 20),       # OUTPUT
    (84, 254, 20),        # DRY
    (176, 254, 20),       # WET
]
RIGHT_KNOBS = [
    (1078, 262, 20),      # VOCAL TO PAD
]

# ---- dials the plug-in places itself (the module panels): radius, and the sprite's size
SPRITE_KNOBS = {
    "knob_m": (20, 60),
    "knob_s": (15, 46),
}
FREEZE_SPRITE = 96        # canvas of the FREEZE key sprites
PUCK_SPRITE = 40          # canvas of the MORPH puck


def glass_rect(rect, rim):
    x, y, w, h = rect
    return (x + rim, y + rim, w - 2 * rim, h - 2 * rim)
