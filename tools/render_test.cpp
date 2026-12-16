// PC-Test des Augen-Renderers: g++ -O2 -Iinclude -Isrc tools/render_test.cpp src/eye.cpp -o /tmp/rt && /tmp/rt out/
// Schreibt ein Bild pro Stimmung (PPM) und misst die Rechenzeit.
#include "eye.h"
#include <cstdio>
#include <chrono>
#include <string>
static void save(Eye &e, const std::string &fn) {
  e.prepare();
  FILE *f = fopen(fn.c_str(), "wb"); fprintf(f, "P6 466 466 255\n");
  for (int y = 0; y < 466; y++) for (int x = 0; x < 466; x++) {
    uint16_t c = e.shade(x, y);
    unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}
static void run(Eye &e, float s) { for (float t = 0; t < s; t += 1 / 30.f) e.update(1 / 30.f); }
int main(int argc, char **argv) {
  std::string o = argc > 1 ? argv[1] : "./";
  EyeConfig cfg;
  { Eye e(cfg); run(e, .5f); save(e, o + "1_wach.ppm"); }
  { Eye e(cfg); run(e, .3f); e.setTilt(true, .8f, -.4f); run(e, .6f); save(e, o + "2_neigung.ppm"); }
  { Eye e(cfg); run(e, .3f); e.tap(); run(e, .8f); save(e, o + "3_verliebt.ppm"); }
  { Eye e(cfg); e.shake(); run(e, 1.53f); save(e, o + "4_schreck.ppm"); }
  { Eye e(cfg); run(e, .3f); e.dizzy(); run(e, 1.0f); save(e, o + "4_schwindelig.ppm"); }
  { Eye e(cfg); run(e, .3f); e.dizzy(); run(e, 3.6f); save(e, o + "5_sauer.ppm"); }
  { Eye e(cfg); run(e, .3f); e.forceSleepy(); run(e, 3.0f); save(e, o + "6_muede.ppm"); }
  { Eye e(cfg); run(e, .3f); e.forceSleepy(); run(e, 13.0f); save(e, o + "7_schlaeft.ppm"); }
  // Zeitmessung: ganzer Inhaltsbereich
  Eye e(cfg); run(e, .5f); e.prepare(); Rect r = e.contentRect();
  auto t0 = std::chrono::steady_clock::now(); volatile uint32_t acc = 0;
  for (int k = 0; k < 20; k++) for (int y = r.y0; y <= r.y1; y++) for (int x = r.x0; x <= r.x1; x++) acc += e.shade(x, y);
  double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20;
  printf("Bereich %dx%d, %.2f ms pro Bild auf dem PC\n", r.x1 - r.x0 + 1, r.y1 - r.y0 + 1, ms);
}

