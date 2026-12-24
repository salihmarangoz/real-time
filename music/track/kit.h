// The kit of REAL TIME: everything a section of the track is made of. README.md says how to use it and what sounds good.
// One generator makes everything pitched (dsp.h, ring): one pulse is a drop of water, 87 a second are the growl, sung slowly it is the voice.
// Instruments return buffers that start exactly on their hit, with peaks near 1 unless noted; Part places, mixes and reports them.
#pragma once
#include "dsp.h"

constexpr int BAR = 16 * S16;                                        // samples. A position is (bar, s): bars from 0, s in sixteenths from the bar's start, fractions allowed. The program's 31.1 (bar 31, beat 1) is (31, 4)
using Fn = std::function<double(double)>;                            // mostly of time, in seconds since the sound's start
double knob(const char* name, double standard);                      // NAME=value render.sh ...: for trials

// ================================================================ pitch
double hz(const std::string& note);                                  // Hicaz on F in just ratios: F Gb A Bb C Db Eb E, octaves count from C. hz("F1") = 43.67, hz("Gb5") = 745.3
double midi(double hz);
const char* motif(int bar, double s);                                // motif M as the growl plays it (F2 C3 Db3 A2 | Bb2 Gb2; M2 in bars 34-35, 38-39 ...); the sub is an octave below

// ================================================================ the throat
constexpr int NF = 7;                                                // formants
struct Vowel { double f[NF], b[NF], a[NF]; };                        // Hz, bandwidth Hz, dB
Vowel vowel(char c, double size = .3);                               // u o O a A e I. size: a mouth against a man's; .3 is the beast, 3 times as long as a man's; .86 a deep singer
Vowel blend(const Vowel& p, const Vowel& q, double x);
using Mouth = std::function<Vowel(double)>;
struct Throat {                                                      // how a throat is built; the defaults are the beast
  double size = .3, wind = .12, flutter = .06, chaos = .003, fold = .5, teeth = .4, chest = 1;       // mouth; air; a rattle at 28 Hz (three per 16th); how unsteady the cords are; drive; hiss per pulse; stone body
  double uni = .8, det = 20, alt = .7, late = .08;                   // a second cord and its cents (every syllable splits in two); every second pulse weaker and later
  double low = .35, shade = 0, hp = 88, flat = .6, mid = 0, notch = 1;   // sines under it; a second throat 16/15 above; high-pass; how hard its three bands are levelled (0 not at all); formants 2-5 louder, dB; the two notches that wander through it
  char on = '-'; bool in = false;                                    // consonant b d g; breathing in: the pulses run backwards
  std::vector<double> times; double drop = 1;                        // the pulses by hand, in seconds, instead of rate(). Slow ones ring longer, each is a drop; drop = 0: each stays a knock
  Throat calm() const { Throat t = *this; t.chaos = .002; t.flutter = 0; t.wind = .1; return t; }    // steady cords, for long notes
};
St throat(long n, const Fn& rate, const Fn& tone, const Fn& env, const Mouth& mouth, const Throat& t, uint64_t seed);   // pulses a second; Hz of the low sines; 0..1: the light: loudness, brightness and drive in one; vowels

struct Syl {                                                         // one cycle of the bass, a syllable
  double s = 0, len = 2, f = 87.35, vel = 1; char c = 'g', v0 = 'a', v1 = 'O';   // position and length in 16ths, pitch, strength 0..1, consonant, first and last vowel
  double rate = 1, rate1 = 0, p = 0, gate = 1, shade = 0;            // pulses per period at the start and at the end (0: same); envelope exponent (0: .28); part of the cycle that sounds; second throat
  bool in = false, rise = false; char room = 0; std::string word;    // backwards; the envelope grows and is cut; walls around it; REAL or TIME instead of vowels
  double talk = .5;                                                  // how far the vowels move, 0 .. 1
  std::vector<double> drops;                                         // the pulses by hand, in 16ths from its start: a word that melts, see melt()
  double env(double t) const;                                        // its light, t in seconds
};
std::vector<Syl> lyrics(const std::string& line, const std::function<double(double)>& note);   // "0+4gaO9|h 9+2duo5!c 4+5=REAL9h", see README.md
St growl(const Syl& y, uint64_t seed);
std::vector<double> melt(double f, double steady, double slow, const std::vector<double>& drops, double wind = 0, double end = 0);   // for Syl::drops, all in 16ths: f pulses a second until `steady`, slowing down until `slow`, then single drops; from `wind` on they get faster again until `end`

struct Note { double t, dur, f, vel, rough = 0; };                   // seconds, Hz, 0..1.2, how much of the beast is left in the voice 0..1
St voice(const std::vector<Note>& notes, double seconds, uint64_t seed, char v0 = 'u', char v1 = 'o', double attack = .20);   // one deep man, legato, slides in from one comma below. F2 to Bb3; attack: of the first note, s
struct Sung { double s, len; const char* note; double vel; char v0, v1; };   // position and length in 16ths; the vowel at the start and at the end, see vowel(); v0 = R or T: the word REAL or TIME
St choir(const std::vector<Sung>& line, double seconds, int men, uint64_t seed, double hoarse = .8, double size = 1);   // men who shout in chorus, everybody a little for himself; cut dead at the end of the line. F3 to Gb4, notes of 2 sixteenths or more
St breath(double seconds, bool in, uint64_t seed);                   // a giant draws breath (cut at its loudest) or lets it out (the rattle slows until it can be counted)

// ================================================================ the low end: kick and sub are one oscillator, so they can only add up
struct Hit { double t, vel, f; };                                    // seconds, 0..1, Hz of the note under it
struct Low { V kick, sub; };
Low lows(int n, const std::vector<Hit>& kicks, const Fn& note, const Fn& amp);
V knock(double vel, uint64_t seed, double click = 1);                                  // what makes a kick a slab of stone: contact, slab, grit
St boom(double seconds, uint64_t seed, double dark = .12);           // one low stroke on F1 with the iron gate over it. dark 0 felt .. 1 steel

// ================================================================ drums and small things. Nothing small has a pitch that stays: longer than five cycles, and a drop becomes a blip
V snare(double vel, uint64_t seed);                                  // a crack, a slab that breaks, grit; .24 s, dry
St hat(double tau, double vel, uint64_t seed);                       // spray on thin iron. tau .018 .. .030 s, open .1
St splash(double vel, uint64_t seed);                                // a slap of water on stone: the hat of bars 32-33
St ghost(double vel, uint64_t seed);                                 // a knuckle on the column
St grit(double seconds, double decay, uint64_t seed, double f0 = 1500, double f1 = 9000);   // sand and splinters that a blow shakes loose
St rain(double seconds, uint64_t seed);                              // rain on a sheet of iron, steady
St drops(double seconds, int count, double r0, double r1, double pw, double decay, uint64_t seed, double spread = 1);   // a splash: bubbles of radius r0..r1 mm, p(r) ~ r^-pw
St plink(double f = 745.3, uint64_t seed = 1);                       // the call X: a drop taps, and rings 15 ms later

struct Mode { double f, tau, a, pan; };
St strike(const std::vector<Mode>& m, double seconds, uint64_t seed, double hard = 1);      // hard: 0 felt .. 1 steel
const std::vector<Mode>& slab();                                     // a stone column. Scale k.f for a smaller stone, k.tau for a duller one
const std::vector<Mode>& gate();                                     // the iron door of the hall, its low modes on the scale; 1 to 2.5 s
St stab(const std::vector<double>& f, double ms, uint64_t seed);     // a chord of iron, struck and choked
St semantron(const std::vector<double>& f, double seconds, double vel, uint64_t seed, const std::vector<double>& turn = {});   // before it had bells, Constantinople called with a struck iron bar. turn: radians added to the phase of each note
St iron(const std::vector<double>& f, double seconds, double vel, uint64_t seed, const std::vector<double>& turn = {});        // both, with the hall behind them until the grid shuts it: the stab of the drop

// ================================================================ rooms: impulse responses with energy 1 (convolve with wet), and rooms that move
St wet(const St& x, const St& ir, double lowcut = 240, int n = 0);   // n samples of x in the room ir (0: as long as x)
const St& hall(const std::string& name = "drop_far", double t60 = 6.5, double seconds = 12.6, bool direct = false);   // the real one, traced in the demo's own geometry: drop_far, drop_close, row_e01 .. row_w14 (tools/acoustics); a shorter t60 dries it, seconds cuts it off
St cistern(double seconds, double stretch, uint64_t seed, double bright = 0);                // the same hall from noise, for sends that are gated; T60 of the real one times stretch
St walls(char kind, double f, uint64_t seed);                        // for one syllable. c a stone coffin, p a well as long as the note f, k a corridor that answers in 64ths, h the hall between its columns
St room(const St& in, const Fn& size, double t60, const Fn& damp, uint64_t seed);            // its size changes while sound is in it: shrinking lifts every wave inside, growing lets them fall. size 1: 23-96 ms; damp: Hz
St underwater(const St& x, double cut = 1200);                       // low-pass and comb echoes of 3-9 ms that drift
St openAir(const St& x, double cut = 3500);                          // no walls: a slap after 3/16 on one side, one after 7/16 on the other, each duller
St deepSpace(const St& x, double t60 = 20);                          // 16 delay lines, no early reflection: size without walls
St ownHalls(const St& x, const std::vector<double>& starts, const St& ir, double back = 8);  // every note (starts: seconds) rings in a hall of its own, which steps back by `back` dB when the next one enters

// ================================================================ tools
void dip(V& g, double t, double depth, double hold, double back, double pre = .002);         // sidechain: down to depth at t (s), held, back along a cosine
struct Reel { long a, b; double x, r0, r1; };                        // tape: the output from sample a to b plays the reel from sample x on, at speed r0 .. r1
St tape(const St& in, const std::vector<Reel>& cuts);
St warp(const St& in, const Fn& needle);                             // free tape: output second t plays second needle(t)
St zoom(const St& world, double land, double in, double ratio, double leave = 0, double out = 1, double ratio2 = 6);   // the fall into a drop: `world` is what sounds there, on its own time. `in` seconds before second `land` it is `ratio` times smaller: faster, higher, quieter; it needs in * (ratio - 1) / ln(ratio) seconds of music before `land`. From second `leave` on it grows past us, ever slower and lower, for `out` seconds
void lowMono(St& x, double f);                                       // everything below f Hz to the middle
double lufs(const St& x, long a = 0, long b = -1);                   // loudness of a stretch, ungated
St loud(St x, double LUFS, long a = 0, long b = -1);                 // x, scaled so that the stretch [a, b) has this loudness

// ================================================================ a part of the track: its bars, its buses, its score
struct Event { std::string track; double t, vel, pitch, dur; };      // seconds of the whole demo, 0..1, MIDI, seconds
struct Part {
  const int a, b, tail;                                              // bars [a, b); what still rings after b may go on for `tail` bars
  Part(int a, int b, int tail) : a(a), b(b), tail(tail), light(size_t(n())) {}
  int n() const { return (b - a + tail) * BAR; }
  long at(int bar, double s = 0) const { return std::lround(((bar - a) * 16 + s) * S16); }   // -> sample in the buses
  double sec(int bar, double s = 0) const { return ((bar - a) * 16 + s) * S16 / SR; }        // -> seconds since bar a

  // ---- any sound on any bus. make() runs later, many at the same time: capture by value
  void put(const std::string& bus, int bar, double s, double dB, std::function<St()> make, double pan = 0);
  St& bus(const std::string& name);                                  // the buffer itself; call play() first to find in it what was put
  void play();                                                       // makes everything that was put so far
  void like(const std::string& name, const std::string& known) { alias[name] = known; }       // a bus of your own is treated like a known one (table in README.md); without this it gets neither equaliser nor ducking

  // ---- the score, with all that belongs to a sound: its rooms, the ducking of the others, its light in the picture
  void kick(int bar, double s, double vel = 1, double f = 0);        // f: Hz of the sub note under it (0: motif)
  void sub(int bar, double s, double len, double f, double vel = 1); // len in 16ths; the growl brings its own
  void snare(int bar, double s, double vel = 1, double open = 3, char in = 0);     // open: 16ths until the hall behind it is shut; in: c p k h, other walls instead of the hall
  void drums(int bar, const char* kick, const char* snare, const char* ghost = "", const char* hat = "", const char* water = "");   // 16 digits (velocity / 9) or dots each
  void say(int bar, const std::string& line, bool far = false, std::function<double(double)> note = nullptr);   // the growl; note(s): Hz, without it the motif. far: only on the bus "far"
  void say(int bar, const Syl& y, bool far = false);                 // one syllable with everything you can set, position y.s
  void strikeIron(int bar, double s, double len, std::vector<const char*> notes, double vel = 1);   // its notes start in the phase the growl has at that moment: they can only add up
  void call(int bar, double s, double dB = -18);                     // X: a point glints in the picture. It makes no sound
  void event(const std::string& track, int bar, double s, double vel, double hz, double len16);   // light in the picture, see README.md
  V light;                                                           // the growl's envelope, before the tape: curve "growl"
  std::vector<Event> events; std::vector<Hit> kicks, snares;         // hits in seconds since bar a
  V duck(char kind) const;                                           // gain curves from the hits so far: g growl, l its lows, s sub, a everything that rings, v the same but gentler

  // ---- space and tape as weapons; all of them exact to the sample
  void hole(int bar, double s, double len, const std::string& buses = "", double ms = 4);     // nothing at all; "" = every bus but the call
  void fade(const std::string& bus, int bar, double s0, double s1, double dB0, double dB1) { fades.push_back({bus, at(bar, s0), at(bar, s1), dB0, dB1}); }   // after the tape: between these sixteenths of the bar the bus goes from dB0 to dB1
  void narrow(int bar, double s, int bar2, double s2, double w = .3, double in = 2400);       // the mix closes to w of its width (in: samples) and opens again at the end
  void scratch(int bar, double s, double len, double from, double r0 = 1, double r1 = 1e9);   // from (bar, s) on, for len 16ths, the tape plays from sixteenth `from` of the same bar, speed r0 .. r1. Must match needle() in src/core/sync.cpp
  void level(int bar, double s, double dB) { levels.push_back({double(at(bar, s)), dB}); }    // from here on the part is so loud. Drive for the master included: the drop has 3 to 4.5
  void bend(int bar, double s, double len, Fn needle) { bends.push_back({at(bar, s), at(bar, s + len), double(at(bar)), std::move(needle)}); }   // free tape: at sixteenth x of the bar one hears sixteenth needle(x) of the same bar, on every bus but the call
  void later(int bar, double s, int bar2, double s2, double delay, double dB, double lowpass = 900, const std::string& buses = "") { echoes.push_back({at(bar, s), at(bar2, s2), std::lround(delay * S16), dB, lowpass, buses}); }   // what these buses ("": all, kick included) play between the two positions is heard once more `delay` 16ths later: darker, left and right exchanged, on the bus "later". A second voice, not an echo
  void free(const std::string& bus) { freed += " " + bus; }          // the tape never touches this bus
  void zero(int bar, double s, int bar2, double s2) { zeros.push_back({at(bar, s) + long(a) * BAR, at(bar2, s2) + long(a) * BAR}); }   // digital zero in the finished track

  // ---- used by song.cpp
  St mix(std::map<std::string, St>* stems, long from, long len);     // everything above in its order; adds the buses' samples [from, from + len) to stems
  std::vector<std::pair<long, long>> zeros;
 private:
  struct Out { std::string bus; long at; double gain, pan; St x; };
  void job(std::function<std::vector<Out>()> f) { todo.push_back(std::move(f)); }
  struct Strike { long at; std::vector<double> f; double sec, v; uint64_t id; }; std::vector<Strike> irons; std::vector<std::function<std::vector<Out>()>> todo; std::map<std::string, St> buses; std::map<std::string, std::string> alias;
  struct Tone { double t, end, f, v; }; std::vector<Tone> tones; struct Hole { long a, b; std::string buses; double ms; }; std::vector<Hole> holes; struct Narrow { long a, b; double w, in; }; std::vector<Narrow> narrows;
  struct Echo { long a, b, d; double dB, lp; std::string buses; }; std::vector<Echo> echoes; struct Bend { long a, b; double bar; Fn needle; }; std::vector<Bend> bends; std::vector<Reel> reels; struct Fade { std::string bus; long a, b; double d0, d1; }; std::vector<Fade> fades; std::string freed = "call"; struct Step { double at, dB; }; std::vector<Step> levels;
};
St master(St x, std::string* log = nullptr);                         // one for the whole track: 25 Hz high-pass, slow glue, a hand on 2.5-5 kHz, soft clip at 8x, limiter at -1 dBTP
