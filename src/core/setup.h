// The window before the film, where one chooses how it is shown.
#pragma once
#include "gpu.h"
#include <SDL3/SDL_video.h>

struct Setup {
  int card = 0;                     // of gpu::cards()
  SDL_DisplayID monitor = 0;
  int w = 1920, h = 1080;           // of the picture, which then fills the monitor or the window, whatever size that has
  bool window = false, sound = true;
};
bool setup(Setup&, const std::vector<gpu::Card>&);      // false: closed without a start
int needs(int w, int h);            // MiB of the card's memory that the whole film takes at this size
