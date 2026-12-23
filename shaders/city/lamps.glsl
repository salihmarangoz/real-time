// The street lamps and what the camera sees of them. Strengths are in kilocandela; one unit of light is 40 lux.
const float LAMP = 1000. / 40;
struct Lamp { vec3 p, c; float i; };                           // place, colour, strength
struct Car { vec3 p; vec2 d; float v; };                       // place, direction, metres per second
struct Dot { vec4 at; vec3 c; float halo; };                   // pixel x, y, height, width; radiance of the dot; share of the halo
struct Streak { vec3 p, c; float near, far; };                 // lamp, intensity; metres from its foot between which the water shows it
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Lamps { Lamp l[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) readonly buffer Cars { Car c[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer Dots { uint draw[4]; Dot d[]; };
layout(buffer_reference, scalar, buffer_reference_align = 4) buffer Streaks { uint draw[4]; Streak s[]; };
