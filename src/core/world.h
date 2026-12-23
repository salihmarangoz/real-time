// What a part of the demo implements, and what it hands to the post chain.
#pragma once
#include <functional>
#include "gpu.h"
#include "math.h"
#include "sync.h"
#include <string>
#include <vector>

struct Look {
  float exposure = 1;              // multiplies the linear picture
  float glare = .08f;              // share of the light the lens scatters (convolution with the aperture's diffraction)
  float bokeh = .016f;             // largest radius of the blur by focus, as a share of the picture's width
  float vignette = .4f, grain = .035f, ca = .0005f;
  f3 lift{0, 0, 0}, gamma{1, 1, 1}, gain{1, 1, 1};
  float saturation = 1, contrast = 1;
  float fade = 1;                  // 0: black
  float white = 0;                 // 1: white-out
  double scale = 0;                // how many times slowed, for the number in the corner; 0: none
  float hud = 1;                   // its opacity
  struct Text { std::string s; float x, y, size = 21, track = .8f, alpha = .8f; int font = 0; float anchor = 0; f3 color{.86f, .86f, .84f}; };
  float rule[4] = {};              // a hairline: x0, x1, y, brightness (0: none)
  std::vector<Text> text;          // UTF-8; x, y (baseline), size, letter spacing in 1/1080 of the height; font 0 Plex Mono Light, 1 Plex Sans ExtraLight; anchor 0 left, .5 centre, 1 right
};
struct Frame {
  VkCommandBuffer c = 0; int slot = 0; double t = 0; float shutter = 1.f / 120; int w = 0, h = 0;
  gpu::Img hdr;                    // rgba16f, linear, scene units
  gpu::Img depth;                  // r32f, distance along the view axis in metres, for focus; 1e30 for sky
  bool apart = false;             // the alpha of hdr is the share of a pixel that something sharp covers (aa.glsl): its edge stays smooth before a background blurred by the lens
  gpu::Img over;                   // optional, any size: light hanging in the air, which stays sharp whatever is behind it; added after the focus pass (only if cam.lens > 0)
  std::function<void(const gpu::Img&)> after;      // optional: draws light that hangs in the air, with a blur of its own, into the picture once motion and focus have blurred it
  Cam cam, cam0;                   // camera at the end and at the start of the shutter (motion blur)
  Look look;
};
struct World {
  virtual ~World() {}
  virtual void load() = 0;         // may take seconds; call progress() now and then
  virtual void render(Frame&) = 0; // fills hdr and depth, sets cam and look; a pure function of f.t
};
World* makeCistern();
World* makeCity();
World* makeSpace();
World* makeSkyTest();              // the storm's sky on a bare stage, in the city's place when SKYTEST is set
void progress(float x);            // loading bar, 0..1 within the current world

namespace post {
void load(int w, int h);
void render(Frame&, const gpu::Img& ldr, float beats = -1, int cut = -1, bool keep = false);      // hdr + depth -> 8 bit, display-referred. cut: the row of cuts.h whose old picture still stands in the eye, beats after it; keep: a cut comes soon
void hold(VkCommandBuffer);        // the last picture that was kept is the old one from now on
gpu::Img& kept();                  // the last picture without its words
void loading(VkCommandBuffer, int slot, const gpu::Img& ldr, float x);      // the picture while things load, x 0..1; the words come once load() is done
}
std::string assetPath(const std::string& rel); // assets/...
bool readFile(const std::string& path, std::vector<u8>& out);
struct Mesh { std::vector<f3> p, n; std::vector<f2> uv; std::vector<u32> idx, id; };
bool loadRtm(const std::string& path, Mesh&);
