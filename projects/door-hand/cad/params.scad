// Door Hand: every measurement you may need to change is in this file.
// Measure your own lock first. The guide shows where each number comes from.

// --- your lock ---------------------------------------------------------------
turn_len   = 34;    // length of the thumb turn
turn_thick = 9;     // thickness of the thumb turn
turn_high  = 16;    // how far the thumb turn stands out from its plate

// --- the drive ---------------------------------------------------------------
wheel_d    = 66;    // hand wheel. Big enough to grip on both sides of the bridge
wheel_t    = 6;
vane_len   = 40;    // the bar on the wheel that the fork pushes
vane_thick = 8;
vane_high  = 8;
post_r     = 14;    // distance of each fork post from the centre
post_d     = 6;     // an M6 bolt also works
post_len   = 7;
gap        = 1.5;   // air between fork face and vane

// --- the servo (standard 40 x 20 mm size) -----------------------------------
servo_l    = 40.6;
servo_w    = 20.6;
servo_hole_l = 49.5;
servo_hole_w = 10;
servo_axis = 10;    // shaft centre, measured from the near end of the servo body
servo_drop = 17;    // from the servo's mounting ears to the face of its metal horn
horn_d     = 20;    // round metal horn
horn_hole  = 14;    // distance across the horn's screw holes

$fn = 72;
