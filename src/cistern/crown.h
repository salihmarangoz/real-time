// The crown: the splash as a lens that throws its picture on the vaults (bars 32-48), and the crown itself, in macro (48-63).
#pragma once
#include "crown_bow.h"
#include "crown_seq.h"
#include <functional>

const float BACK = 4.2f;                                // brightness of the hall behind the drop at 56.0, where trio.cpp hands the picture over
const f3 UNDER(6, -29, 7), UNDERDIR(-.0095f, 1, -.045f);         // the cut at 62.0: where the camera is under the drop (mm outwards, up, sideways), and which way it looks

struct WaterMesh { gpu::Buf v, i; gpu::Accel as; u32 nv = 0, nt = 0; };         // v: position and packed normal, 16 bytes (CV in crown_mesh.glsl)
const float NM_RED = 680, NM_VIOLET = 420; float waterN(float nm);     // refractive index
std::vector<f4> spectrum(int sets);                                             // 1, 2, 4 ... samples of the spectrum: colour, place between red and violet; each set adds up to white
Mesh waterFrame(const MeshSeq&, int frame); float floorAt0(const Mesh&);         // one shape of the water; the height of its lowest surface on the axis
struct Crown {
  Hall* hall = nullptr; static double unit();                                    // seconds of the fluid simulation's unit of time
  static void drop(WaterMesh&); static WaterMesh upload(const Mesh&);
  // ---- the projection: one map of the upper hemisphere per state of the frozen crown (gobo.glsl)
  static const int GOBO = 2048, MIPS = 6; int states = 0, skip = 0; int layer(int k) const { return std::min(std::max(k - skip, 0), states - 1); } gpu::Img gobo, when; gpu::Buf whenUp; std::vector<double> jumps;     // jumps[i]: light time at which state i begins
  void load(Hall&, bool onlyProjection = false);
  // The water shapes the source's light in this picture: call between Hall::prepare and Hall::put. A point at distance r shows the state
  // that was there when its light left, so a new pattern spreads at the speed of light inside the old one.
  void project(Frame&, const View&, Params&);
  // ---- the crown itself, in macro: water with real refraction, light crossing it at walking pace (bars 48-63)
  struct Macro {                                     // matches Macro in shaders/cistern/crown_field.glsl
    f3 pos, fwd, right, up; float tx, ty; f3 L; float box; WaveRef wave, bowWave; u64 cv, ci; f3 lo; float cell; int dim[3], tlas;
    int light, path, light2, path2, air, env, noise, w, h, frame, show; float mist, milk, bite, echo, srcR, srcGain, exposure, envGain, envBlur, phase, falloff, near, far, lit; f4 ball; int bow; float bowMilk, bowMist, bowBite, bowNear, bowFar; f3 sky; f4 glint; float silk; f2 lens; f4 hue; f2 skin; float pure, body, gloss; f4 strip, lamp[3]; float lampSize; f4 falls; float halo; };
  struct MacroView { Cam cam; f3 with; double scale = 3e10, needle = 0, hall = 0;       // with: where the thing is that the camera goes with (metres), so that it stays sharp and what stands still is blurred; hall: light time in the hall, which is as good as frozen while the light is in the crown
    MovingWater* water = nullptr; double matter = 0; const Groove *lit = nullptr, *play = nullptr; bool bow = false; float bowMilk = .35f, bowMist = 1, silk = .8f, cold = 1, skin = 0, pure = 1, body = .6f, gloss = 1; f4 strip{1, 0, .04f, 0}; f3 sky{82, 112, 150}; f4 glint{0, 0, 0, 0};  // water: this sequence at the moment 'matter' (seconds) instead of the frozen crown; lit: what lights the hall, normally the main groove; play: what the source plays; bow: with the drop that makes the rainbow; sky: light of the well's mouth above; glint: one point, position (metres) and strength; cold: 1: the hall is grey and cold, so that the lamp is the one warm thing; 0: as its light left it; skin: how bright the very edge of the front is; pure: chroma of the rainbow; body: chroma of the light that hangs in the water; gloss: the hall's brightness in mirrors; strip: a narrow cold light for outer reflections: direction (x, z), sine of its half width, brightness
    double clock = 0; float bowBite = 0, bowNear = 0, bowFar = 15.6f, fell = 0, far = 0; f4 lamp[3], falls{0, 0, 0, 0}; float lampSize = 0, halo = 0;                                      // falls: a second round drop, centre and radius, metres; halo: how much the lamp's mist is a ball round it, 0..1; clock: slow motion of the seconds in which needle counts, where that isn't scale; bowBite: by how much the rainbow's coloured rim is lifted above the white that it encloses, 0..1; bowNear, bowFar: how near to the drop and how far from it there is light of its bow, in radii; fell: how far the round drop has fallen, metres; far: how much what stands far behind is blurred at least, radians; the three laser lamps (lamps.glsl): place, brightness; radius of their discs
    float fine = 1, exposure = .3f, mist = .005f, milk = 1.4f, bite = 1.2f, echo = 1, srcR = .001f, srcGain = 8e3f, envGain = 2, phase = .55f, falloff = 1.3f; Look look; };          // fine: less than 1: only stronger edges get more rays; mist, milk: how much air and water scatter; bite: contrast of the light field
  struct Shot { double b0, b1; std::function<void(double, double, MacroView&)> f; };       // (u in 0..1, seconds, out)
  std::vector<Shot> shots; MovingWater fall, rise; WaterMesh hero; f3 heroL; float heroBox = 0; gpu::Tlas ts; gpu::Img light, path, light2, path2, air, env, over; gpu::Buf mp; Wave wave, bowWave; Aa aa; Groove last, sunk, groove, gold, steady, flash, burst, ember; Bow bow; f3 ball; float ballR = .0015f; double envAt = -1e9; std::vector<double> lightClock;          // clocks: light time in the hall and matter's own time since bar 58
  static constexpr float CELL = .0002f, RIDE = .00346f; static const int DX = 512, DY = 288, DZ = 512, VMIPS = 4, ENV = 1024;
  static Cam nave(double bar);                       // 46.5-48: the nave with the splash in its middle, and the fall into it, metres
  std::function<void(double, MacroView&)> toDrop;    // the camera's way from the rim to the drop of bars 52-56 (trio.cpp)
  void script(); MacroView at(double t); void around(Frame&, double hall, const Groove&); void render(Frame&, const Groove& hallGroove);          // at: the shot at the moment t; around: the map of the hall round the splash, at a time of the light in it
private:
  void loadHero(const Mesh&, u64 key); void bakeLight(const std::string& cache);
  void bake(const std::vector<int>& pick, const std::string& cache);
};
