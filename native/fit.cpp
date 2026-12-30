// Joint two-field fit for 8 x 2 cells. Quiet shares a sprite code across
// two rows. Loud uses a separate code on every row.
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include <string>
#include <vector>
using namespace std;
struct Colour {
  Colour operator+(Colour b) const { return {y + b.y, u + b.u, v + b.v}; }
  Colour operator-(Colour b) const { return {y - b.y, u - b.u, v - b.v}; }
  float norm() const { return y * y + .38f * u * u + .25f * v * v; }
  float y, u, v;
};
float sq(float x) { return x * x; }
constexpr int W = 192, H = 200;
// Both refinement passes minimize the same 4 x 4 luma penalty.
constexpr float windowWeight = 6.0f;
float gaps[256];
bool useLoud;
struct Pixel {
  float cost[256];
  int best;
  Colour target;
  void read(const Colour *pal, const float *maxGap) {
    cin >> target.y >> target.u >> target.v;
    best = 0;
    for (int k = 0; k < 256; k++) {
      auto a = pal[k / 16], b = pal[k % 16];
      gaps[k] = a.y - b.y;
      float jump = abs(a.y - b.y);
      cost[k] = sq((a.y + b.y) * .5f - target.y) +
                .38f * (sq((a.u + b.u) * .5f - target.u) +
                        sq((a.v + b.v) * .5f - target.v)) +
                0.065f * sq(jump) + .003f * (sq(a.u - b.u) + sq(a.v - b.v)) +
                2 * sq(max(0.f, jump - 120));
      if (useLoud) {
        cost[k] = maxGap[k] > 210
                      ? 1e9f
                      : sq((a.y + b.y) * .5f - target.y) +
                            .38f * sq((a.u + b.u) * .5f - target.u) +
                            .25f * sq((a.v + b.v) * .5f - target.v) +
                            .012f * sq(jump) +
                            .00055f * (sq(a.u - b.u) + sq(a.v - b.v));
      }
      if (cost[k] < cost[best])
        best = k;
    }
  }
};
Pixel pixels[H][W];
using Palette = array<int, 10>;
Palette ink[2][H];
struct Cell {
  int x, y;
  int screen[2][2]; // phase, row
  int bitmap[2][2], sprite[2][2];
  float score(bool write = false) {
    float total = 0;
    if (write)
      for (int f : {0, 1})
        bitmap[f][0] = bitmap[f][1] = sprite[f][0] = sprite[f][1] = 0;
    // Loud has independent sprite samples on both rows.
    int rows = useLoud ? 1 : 2;
    for (int first = 0; first < 2; first += rows)
      for (int dx = 0; dx < 8; dx += 2) {
        float best = 1e30;
        int code = 0, bits = 0;
        for (int a = 0; a < 4; a++)
          for (int b = 0; b < 4; b++) {
            float sum = 0, drift = 0;
            int mask = 0;
            for (int j = first; j < first + rows; j++) {
              int sa = screen[0][j], sb = screen[1][j];
              int l = a ? ink[0][y][a == 2 ? 2 + x / 24 : a / 2] : sa % 16;
              int r = b ? ink[1][y][b == 2 ? 2 + x / 24 : b / 2] : sb % 16;
              for (int i : {0, 1}) {
                const float *c = pixels[y + j][x + dx + i].cost;
                const float v[] = {c[16 * l + r], c[16 * l + sb / 16],
                                   c[(sa & 240) + r], c[(sa & 240) + sb / 16]};
                int id = (v[1] < v[0]);
                if (v[2] < v[id])
                  id = 2;
                if (v[3] < v[id])
                  id = 3;
                sum += v[id];
                drift +=
                    gaps[16 * (id & 2 ? sa / 16 : l) + (id & 1 ? sb / 16 : r)];
                mask = mask * 4 + id;
              }
            }
            sum += (useLoud ? .025f : .1f) * sq(drift);
            if (sum < best) {
              best = sum;
              code = a * 4 + b;
              bits = mask;
            }
          }
        total += best;
        if (write)
          for (int f : {0, 1}) {
            for (int j = first; j < first + rows; j++) {
              sprite[f][j] = 4 * sprite[f][j] + ((code >> (2 - 2 * f)) & 3);
              for (int i : {0, 1})
                bitmap[f][j] =
                    2 * bitmap[f][j] +
                    ((bits >> (4 * (first + rows - j) - 1 - 2 * i - f)) & 1);
            }
          }
      }
    return total;
  }
  void refine(int pass) {
    for (int i : {0, 1})
      for (int j : {0, 1}) {
        auto &s = screen[i ^ (pass % 2)][j];
        for (int shift : {4, 0}) {
          int choice = s;
          float best = score();
          for (int k = 0; k < 16; k++) {
            s = (s & ~(15 << shift)) | (k << shift);
            float v = score();
            if (v < best) {
              best = v;
              choice = s;
            }
          }
          s = choice;
        }
      }
  }
  void seed(mt19937 &rng) {
    for (int j : {0, 1}) {
      int lo = pixels[y + j][x + rng() % 8].best,
          hi = pixels[y + j][x + rng() % 8].best;
      if (rng() % 2)
        swapPair(lo);
      if (rng() % 2)
        swapPair(hi);
      screen[0][j] = (hi & 240) + lo / 16;
      screen[1][j] = 16 * (hi % 16) + lo % 16;
    }
  }
  static void swapPair(int &k) { k = 16 * (k % 16) + k / 16; }
};
Cell cells[H / 2][W / 8];
struct Segment {
  int phase, reg, start, end;
  void optimize() {
    int left = reg < 2 ? 0 : 3 * (reg - 2), right = reg < 2 ? 24 : left + 3;
    auto set = [&](int c) {
      for (int y = start; y < end; y++)
        ink[phase][y][reg] = c;
    };
    int choice = ink[phase][start][reg];
    float best = 1e30;
    for (int i = 0; i < 16; i++) {
      int c = i;
      set(c);
      float err = 0;
      for (int y = start / 2; y < end / 2; y++)
        for (int x = left; x < right; x++)
          err += cells[y][x].score();
      if (err < best) {
        best = err;
        choice = c;
      }
    }
    set(choice);
  }
};
// Track overlapping 4 x 4 sums of A minus B luma. Reconsider each
// pixel's two bitmap bits while keeping the fitted underlay intact.
float windows[H + 3][W + 3], delta[H][W];
void balance(const Colour *pal) {
  for (int pass = 0; pass < 5; pass++) {
    for (int n = 0; n < H * W; n++) {
      int k = pass % 2 ? H * W - 1 - n : n;
      int x = k % W, y = k / W, bit = 128 >> (x % 8);
      Cell &cell = cells[y / 2][x / 8];
      int colour[2][2];
      for (int f : {0, 1}) {
        int s = cell.screen[f][y % 2],
            code = (cell.sprite[f][0] >> (6 - 2 * (x % 8 / 2))) & 3;
        colour[f][0] =
            code ? ink[f][y][code == 2 ? 2 + x / 24 : code / 2] : s % 16;
        colour[f][1] = s / 16;
      }
      float old = delta[y][x], sum = 0;
      for (int j = y; j < y + 4; j++)
        for (int i = x; i < x + 4; i++)
          sum += windows[j][i] - old;
      float best = 1e30, d = 0;
      int choice = 0;
      for (int ab = 0; ab < 4; ab++) {
        int a = colour[0][ab / 2], b = colour[1][ab % 2];
        float diff = pal[a].y - pal[b].y;
        float error = pixels[y][x].cost[a * 16 + b] +
                      (pass ? windowWeight : 0.f) *
                          (sq(diff) / 16 + 2 * sum * diff / 256);
        if (error < best) {
          best = error;
          d = diff;
          choice = ab;
        }
      }
      for (int j = y; j < y + 4; j++)
        for (int i = x; i < x + 4; i++)
          windows[j][i] += d - old;
      delta[y][x] = d;
      for (int f : {0, 1}) {
        int &bits = cell.bitmap[f][y % 2];
        bits = (bits & ~bit) | ((choice >> (1 - f)) & 1) * bit;
      }
    }
  }
}
// Each quad has 16 underlay combinations and 256 bitmap masks. For
// each trial use the exact change in squared 4x4 neighbourhood means.
// Overlap weights count how many windows contain both pixels.
void refineQuads() {
  for (int pass = 0; pass < 4; pass++)
    for (int n = 0; n < W * H / 4; n++) {
      int k = pass % 2 ? W * H / 4 - 1 - n : n;
      int x = 2 * (k % (W / 2)), y = 2 * (k / (W / 2));
      auto &cell = cells[y / 2][x / 8];
      float sum[4] = {}, old[4], chosen[4] = {};
      for (int i = 0; i < 4; i++) {
        int u = x + i % 2, v = y + i / 2;
        old[i] = delta[v][u];
        for (int j = v; j < v + 4; j++)
          for (int l = u; l < u + 4; l++)
            sum[i] += windows[j][l];
      }
      float best = 1e30;
      int sprite = 0, mask = 0;
      for (int sc = 0; sc < 16; sc++) {
        float err[4][4], d[4][4];
        for (int i = 0; i < 4; i++) {
          int colours[2][2];
          for (int f : {0, 1}) {
            int s = cell.screen[f][i / 2], code = f ? sc % 4 : sc / 4;
            colours[f][0] =
                code ? ink[f][y][code == 2 ? 2 + x / 24 : code / 2] : s % 16;
            colours[f][1] = s / 16;
          }
          for (int id = 0; id < 4; id++) {
            int pair = 16 * colours[0][id / 2] + colours[1][id % 2];
            float z = gaps[pair] - old[i];
            d[i][id] = z;
            err[i][id] = pixels[y + i / 2][x + i % 2].cost[pair] +
                         (16 * z * z + 2 * z * sum[i]) * windowWeight / 256;
          }
        }
        for (int bits = 0; bits < 256; bits++) {
          int a = bits & 3, b = (bits >> 2) & 3, c = (bits >> 4) & 3,
              e = bits >> 6;
          float q = d[0][a], r = d[1][b], s = d[2][c], t = d[3][e];
          float cost = err[0][a] + err[1][b] + err[2][c] + err[3][e] +
                       2 * windowWeight / 256 *
                           (12 * (q + t) * (r + s) + 9 * (q * t + r * s));
          if (cost < best) {
            best = cost;
            mask = bits;
            sprite = sc;
            for (int i = 0; i < 4; i++)
              chosen[i] = d[i][(bits >> (i * 2)) & 3];
          }
        }
      }
      for (int f : {0, 1}) {
        int shift = 6 - x % 8;
        cell.sprite[f][0] = (cell.sprite[f][0] & ~(3 << shift)) |
                            ((f ? sprite % 4 : sprite / 4) << shift);
      }
      for (int i = 0; i < 4; i++) {
        int u = x + i % 2, v = y + i / 2;
        for (int j = v; j < v + 4; j++)
          for (int l = u; l < u + 4; l++)
            windows[j][l] += chosen[i];
        delta[v][u] += chosen[i];
        for (int f : {0, 1}) {
          int &bits = cell.bitmap[f][i / 2];
          int bit = 128 >> (u % 8);
          bits = (bits & ~bit) | (((mask >> (2 * i + 1 - f)) & 1) * bit);
        }
      }
    }
}
#include "loud.hpp"
#include "schedule.hpp"
#include "surround.hpp"
int main(int argc, char **argv) {
#ifdef _WIN32
  // The packed palettes and bitmap contain arbitrary bytes, including LF.
  if (_setmode(_fileno(stdout), _O_BINARY) == -1)
    return 1;
#endif
  if (argc != 3 ||
      (string(argv[2]) != "black" && string(argv[2]) != "grey" &&
       string(argv[2]) != "black-7plus1") ||
      (string(argv[1]) != "loud" && string(argv[1]) != "quiet"))
    return 1;
  useLoud = string(argv[1]) == "loud";
  Colour pal[16];
  for (auto &c : pal)
    cin >> c.y >> c.u >> c.v;
  if (useLoud)
    for (auto &v : loud::gap)
      cin >> v;
  int pos = 0;
  for (auto &row : pixels)
    for (auto &p : row) {
      p.read(pal, loud::gap);
      loud::target[pos++] = {p.target.y, p.target.u, p.target.v};
    }
  int n;
  cin >> n;
  if (!cin)
    return 1;
  if (n != 152)
    return 1;
  vector<Segment> schedule(n);
  for (auto &s : schedule)
    cin >> s.phase >> s.reg >> s.start >> s.end;
  if (!cin)
    return 1;
  for (auto s : schedule)
    if (s.phase < 0 || s.phase >= 2 || s.reg < 0 || s.reg >= 10 ||
        s.start < 0 || s.end > H || s.start >= s.end || s.start % 2 ||
        s.end % 2)
      return 1;
  mt19937 rng(6510);
  for (int y = 0; y < H; y++) {
    ink[0][y] = {0, 15, 2, 14, 12, 10, 6, 9, 4, 3};
    ink[1][y] = {11, 1, 14, 12, 6, 9, 10, 4, 3, 2};
  }
  for (int y = 0; y < H; y += 2)
    for (int x = 0; x < W; x += 8) {
      auto &cell = cells[y / 2][x / 8];
      cell.x = x;
      cell.y = y;
      cell.seed(rng);
    }
  for (int pass = 0; pass < (useLoud ? 6 : 4); pass++) {
    for (auto &row : cells)
      for (auto &cell : row) {
        cell.refine(pass);
        Cell trial = cell;
        trial.seed(rng);
        trial.refine(pass + 1);
        trial.refine(pass);
        if (trial.score() < cell.score())
          cell = trial;
      }
    if (useLoud && pass >= 2) {
      chooseSchedule(pass % 2, schedule);
      chooseSchedule(1 - pass % 2, schedule);
    } else
      for (auto &s : schedule)
        s.optimize();
  }
  for (auto &field : ink)
    for (auto &p : field)
      for (int c : p)
        cout.put(c);
  for (auto &row : cells)
    for (auto &cell : row) {
      cell.refine(0);
      cell.score(true);
    }
  if (useLoud)
    loud::refine(pal);
  else {
    balance(pal);
    refineQuads();
  }
  if (string(argv[2]) == "black") {
    array<array<int, 3>, 16> rgb;
    for (auto &colour : rgb)
      for (int &component : colour)
        if (!(cin >> component))
          return 1;
    Surround{0, 0}.adapt(pal, true, &rgb);
  } else if (string(argv[2]) == "black-7plus1") {
    Surround chosen{8, 8};
    double best = 1e30;
    for (int left = 0; left < 7; left++)
      for (int i : {0, 1}) {
        Surround test{left + i, left + 1 - i};
        double loss = test.adapt(pal, false);
        if (loss < best) {
          chosen = test;
          best = loss;
        }
      }
    if (best >= 1e30)
      return 1;
    chosen.adapt(pal, true);
    cout.put(chosen.mask).put(chosen.wide);
  }
  for (auto &row : cells)
    for (auto &cell : row) {
      for (int f : {0, 1}) {
        for (int j : {0, 1})
          cout.put(cell.screen[f][j]).put(cell.bitmap[f][j]);
        cout.put(cell.sprite[f][0]);
        if (useLoud)
          cout.put(cell.sprite[f][1]);
      }
    }
}
