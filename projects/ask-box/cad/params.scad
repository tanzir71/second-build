// Ask Box: measurements shared by the front and the back.
w = 104;          // outside width
h = 118;          // outside height
d = 52;           // outside depth
r = 16;           // corner radius
wall = 2.4;
speaker_d = 50;   // speaker cone opening
speaker_y = 20;   // speaker centre above the middle
button_d  = 28.4; // 28 mm panel button. Arcade buttons need 28 or 30
button_y  = -30;
$fn = 72;

module shape(o = 0) { offset(r - o) square([w - 2 * r, h - 2 * r], center = true); }
