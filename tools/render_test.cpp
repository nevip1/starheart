// PC-Test des Augen-Renderers:
//   g++ -O2 -Iinclude -Isrc tools/render_test.cpp src/eye.cpp -o /tmp/rt && /tmp/rt out/
// Schreibt ein Bild pro Stimmung (PPM, mit dem schnellen Zeichner), vergleicht ihn
// mit dem genauen Pixel-für-Pixel-Weg (shade) und misst die Rechenzeit.
#include "eye.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <string>
static uint16_t buf[466 * 466];
static int worst = 0;
static void save(Eye &e, const std::string &fn, bool exact = true) {
  e.prepare();
  for (int y = 0; y < 466; y++) e.renderRow(y, 0, 465, buf + y * 466, 1);
  long diff = 0; int mx = 0;
  for (int y = 0; y < 466; y++) for (int x = 0; x < 466; x++) {
    uint16_t a = buf[y * 466 + x], b = e.shade(x, y);
    if (a != b) {
      diff++;
      int d = abs((a >> 11) - (b >> 11)) * 8;
      d = d > abs(((a >> 5) & 63) - ((b >> 5) & 63)) * 4 ? d : abs(((a >> 5) & 63) - ((b >> 5) & 63)) * 4;
      d = d > abs((a & 31) - (b & 31)) * 8 ? d : abs((a & 31) - (b & 31)) * 8;
      if (d > mx) mx = d;
    }
  }
  if (exact && mx > worst) worst = mx;   // Herz/Spirale: aus Masken, Kanten dürfen leicht abweichen
  printf("%-18s abweichende Pixel: %5ld, max. Farbabstand %3d\n", fn.c_str() + fn.rfind('/') + 1, diff, mx);
  FILE *f = fopen(fn.c_str(), "wb"); fprintf(f, "P6 466 466 255\n");
  for (int i = 0; i < 466 * 466; i++) {
    uint16_t c = buf[i];
    unsigned char rgb[3] = {(unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}
static void run(Eye &e, float s) { for (float t = 0; t < s; t += 1 / 30.f) e.update(1 / 30.f); }
static double timeIt(Eye &e, bool fast) {
  e.prepare(); Rect r = e.contentRect();
  auto t0 = std::chrono::steady_clock::now(); volatile uint32_t acc = 0;
  for (int k = 0; k < 20; k++) for (int y = r.y0; y <= r.y1; y++) {
    if (fast) { e.renderRow(y, r.x0, r.x1, buf, 1); acc += buf[0]; }
    else for (int x = r.x0; x <= r.x1; x++) acc += e.shade(x, y);
  }
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20;
}
int main(int argc, char **argv) {
  std::string o = argc > 1 ? argv[1] : "./";
  EyeConfig cfg;
  auto mk = [&]() { Eye *e = new Eye(cfg); if (!e->buildSprites()) { printf("Masken fehlgeschlagen\n"); exit(1); } return e; };
  { Eye &e = *mk(); run(e, .5f); save(e, o + "1_wach.ppm"); }
  { Eye &e = *mk(); run(e, .3f); e.setTilt(true, .8f, -.4f); run(e, .6f); save(e, o + "2_neigung.ppm"); }
  { Eye &e = *mk(); run(e, .3f); e.tap(); run(e, .8f); save(e, o + "3_verliebt.ppm", false); }
  { Eye &e = *mk(); run(e, .3f); e.shake(); run(e, 1.0f); save(e, o + "4_schwindelig.ppm", false); }
  { Eye &e = *mk(); run(e, .3f); e.shake(); run(e, 3.6f); save(e, o + "5_sauer.ppm"); }
  { Eye &e = *mk(); run(e, .3f); e.forceSleepy(); run(e, 3.0f); save(e, o + "6_muede.ppm"); }
  { Eye &e = *mk(); run(e, .3f); e.forceSleepy(); run(e, 13.0f); save(e, o + "7_schlaeft.ppm"); }
  for (int m = 0; m < 2; m++) {
    Eye &e = *mk(); run(e, .5f);
    if (m) { e.shake(); run(e, 1.0f); }
    printf("%s: genau %.2f ms, schnell %.2f ms pro Bild (PC)\n", m ? "schwindelig" : "wach", timeIt(e, false), timeIt(e, true));
  }
  return worst > 0 ? 1 : 0;    // normale Stimmungen müssen pixelgleich sein
}
