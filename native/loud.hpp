// Adapted from MUCSUIFLI native/refine.cpp (MIT). Here each screen
// byte covers just one row; each sprite selector covers a 2 x 1 patch.
namespace loud {
constexpr int N = W * H;
struct Vec {
  float y, u, v;
  Vec operator+(Vec q) const { return {y + q.y, u + q.u, v + q.v}; }
  Vec operator-(Vec q) const { return {y - q.y, u - q.u, v - q.v}; }
  Vec operator*(float s) const { return {y * s, u * s, v * s}; }
  float norm() const { return y * y + .28f * (u * u + .64f * v * v); }
};

struct Row {
  int fg, bg;
};
struct Group {
  int sel;
  int start;
};
Row cells[N / 8];
Group groups[N / 2];
int matrix[N], key[N], pairval[N], masks[N];
Vec colors[16], target[N];
float gap[256];
int under(const Group &g, int f, int code) {
  return ink[f][g.start / W][code == 2 ? 2 + (g.start % W) / 24 : code / 2];
}
int selectBg(const Group &g, int s, int bg) {
  return (s >= 4 ? 16 * under(g, 0, s / 4) : bg & 240) |
         (s % 4 ? under(g, 1, s % 4) : bg & 15);
}
vector<int> ids;
// A seeded std::shuffle still varies between C++ libraries. Draw from
// the low bits with rejection to keep the original Mac visit order.
void visitOrder(vector<int> &items, mt19937 &rng) {
  for (size_t i = 0; i + 1 < items.size(); ++i) {
    const auto remaining = items.size() - i;
    unsigned mask = 1;
    while (mask < remaining - 1)
      mask = (mask << 1) | 1;
    unsigned offset;
    do {
      offset = rng() & mask;
    } while (offset >= remaining);
    swap(items[i], items[i + offset]);
  }
}

struct Error {
  Vec image, pulse;
  float busy; // spatial density of flickering pixels, kept unsigned
  Error operator+(Error b) const {
    return {image + b.image, pulse + b.pulse, busy + b.busy};
  }
  Error operator-(Error b) const {
    return {image - b.image, pulse - b.pulse, busy - b.busy};
  }
  Error operator*(float f) const { return {image * f, pulse * f, busy * f}; }
  float dot(Error b) const {
    return image.y * b.image.y + image.u * b.image.u + image.v * b.image.v +
           pulse.y * b.pulse.y + pulse.u * b.pulse.u + pulse.v * b.pulse.v +
           busy * b.busy;
  }
};
struct Kernel {
  float space, time, area;
  Error operator*(Error a) const {
    return {a.image * space, a.pulse * time, a.busy * area};
  }
} K[4][4];
Error feature[256], gradient[N];
float weights[256];
float extra[256], sensitivity[N], costHere[N][256];

vector<int> spans[N / 8];
vector<int> tiles;
inline int pixel(int f, int b, int m) {
  return ((m & 2 ? f : b) & 240) | ((m & 1 ? f : b) & 15);
}
void spreadError(int z, Error d) {
  int x = z % W, y = z / W;
  for (int j = max(-3, -y); j <= min(3, H - 1 - y); j++) {
    int p = z + j * W;
    for (int i = max(-3, -x); i <= min(3, W - 1 - x); i++) {
      gradient[p + i] = gradient[p + i] + K[abs(j)][abs(i)] * d;
    }
  }
}
struct Move {
  float price = 0;
  int count = 0;
  struct Point {
    int z, p;
    Error d;
  };
  Point pts[8];
  void add(int z, int p) {
    int q = pairval[z];
    if (p == q)
      return;
    Error d = feature[p] - feature[q];
    price += costHere[z][p] - costHere[z][q] + d.dot(gradient[z] * 2 + d);
    for (int i = 0; i < count; i++) {
      int u = pts[i].z;
      int y = abs(u / W - z / W), x = abs(u % W - z % W);
      if (x < 4 && y < 4)
        price += 2 * d.dot(K[y][x] * pts[i].d);
    }
    assert(count < 8);
    pts[count++] = {z, p, d};
  }
  void commit() const {
    for (int i = 0; i < count; i++) {
      auto pt = pts[i];
      pairval[pt.z] = pt.p;
      spreadError(pt.z, pt.d);
    }
  }
};
int choices(int z, int *v) {
  auto &cell = cells[matrix[z]];
  auto &g = groups[key[z]];
  int b = selectBg(g, g.sel, cell.bg);
  int n = 0;
  for (int i = 0; i < 4; i++) {
    int p = pixel(cell.fg, b, i);
    if (weights[p] < 1e5 && p != pairval[z])
      v[n++] = i;
  }
  return n;
}
int value(int z, int mask) {
  auto &c = cells[matrix[z]];
  auto &g = groups[key[z]];
  return pixel(c.fg, selectBg(g, g.sel, c.bg), mask);
}
void tweakBits(int z, int w = -1) {
  int v[4], u[4];
  int n = choices(z, v), m = w < 0 ? 0 : choices(w, u);
  float price = -.002f;
  int b = -1, c = -1;
  Move best;
  for (int i = 0; i < n; i++) {
    Move a;
    a.add(z, value(z, v[i]));
    if (w < 0) {
      if (a.price < price) {
        best = a;
        b = v[i];
        price = a.price;
      }
    } else {
      for (int j = 0; j < m; j++) {
        Move t = a;
        t.add(w, value(w, u[j]));
        if (t.price < price) {
          best = t;
          b = v[i];
          c = u[j];
          price = t.price;
        }
      }
    }
  }
  if (b >= 0) {
    best.commit();
    masks[z] = b;
    if (w >= 0)
      masks[w] = c;
  }
}
// Change a complete physical colour byte, including aliases on other lines.
void recolor(int idx, bool fore) {
  auto &cell = cells[idx];
  int &which = fore ? cell.fg : cell.bg;
  int pos[8], bits[8], size = 0;
  for (int z : spans[idx]) {
    int s = groups[key[z]].sel;
    int f = fore ? masks[z]
                 : ((3 - masks[z]) & ((s >= 4 ? 0 : 2) | (s % 4 ? 0 : 1)));
    if (f) {
      pos[size] = z;
      bits[size++] = (f >> 1) * 240 + (f & 1) * 15;
    }
  }
  if (!size)
    return;
  Move best;
  int chosen = which;
  for (int a = 0; a < 256; a++) {
    if (a == which)
      continue;
    Move t;
    for (int j = 0; j < size; j++) {
      int z = pos[j], p = (pairval[z] & ~bits[j]) | (a & bits[j]);
      if (weights[p] > 1e5) {
        t.price = 1e8;
        break;
      }
      t.add(z, p);
    }
    if (t.price < best.price - .002) {
      best = t;
      chosen = a;
    }
  }
  best.commit();
  which = chosen;
}
// A selector change and a bitmap change can be profitable together even
// when neither works alone. Evaluate all 16 selectors x 16 pixel masks.
void patch(int k) {
  auto &g = groups[k];
  int x = g.start;
  auto &c = cells[matrix[x]];
  Move best;
  int chosen = -1, bits = 0;
  for (int sc = 0; sc < 16; sc++) {
    int bg = selectBg(g, sc, c.bg);
    for (int a = 0; a < 4; a++) {
      Move first;
      first.add(x, pixel(c.fg, bg, a));
      for (int b = 0; b < 4; b++) {
        Move trial = first;
        trial.add(x + 1, pixel(c.fg, bg, b));
        if (trial.price < best.price - .01f) {
          best = trial;
          chosen = sc;
          bits = a + 4 * b;
        }
      }
    }
  }
  if (chosen >= 0) {
    g.sel = chosen;
    masks[x] = bits % 4;
    masks[x + 1] = bits / 4;
    best.commit();
  }
}
// Import both screen nibbles, the two sprite selectors and the bitmap bits.
void load() {
  for (int z = 0; z < N; z++) {
    int x = z % W, y = z / W, m = matrix[z] = z / 8,
        q = key[z] = y * (W / 2) + x / 2;
    auto &c = ::cells[y / 2][x / 8];
    if (x % 8 == 0) {
      ids.push_back(m);
      int a = c.screen[0][y % 2], b = c.screen[1][y % 2];
      cells[m] = {(a & 240) + b / 16, 16 * (a % 16) + b % 16};
    }
    if (x % 2 == 0) {
      int shift = 6 - x % 8;
      groups[q] = {4 * ((c.sprite[0][y % 2] >> shift) & 3) +
                       ((c.sprite[1][y % 2] >> shift) & 3),
                   z};
      tiles.push_back(q);
    }
    spans[m].push_back(z);
    int bit = 128 >> (x % 8);
    masks[z] =
        (c.bitmap[0][y % 2] & bit ? 2 : 0) + (c.bitmap[1][y % 2] & bit ? 1 : 0);
    pairval[z] = value(z, masks[z]);
  }
}
void save() {
  for (int z = 0; z < N; z++) {
    assert(pairval[z] == value(z, masks[z]) && gap[pairval[z]] <= 210);
    int x = z % W, y = z / W;
    auto &c = ::cells[y / 2][x / 8];
    auto r = cells[z / 8];
    for (int f : {0, 1}) {
      int shift = 4 - 4 * f;
      c.screen[f][y % 2] = 16 * ((r.fg >> shift) & 15) + ((r.bg >> shift) & 15);
      int bit = 128 >> (x % 8);
      int &b = c.bitmap[f][y % 2];
      b = (b & ~bit) | ((masks[z] & (2 >> f)) ? bit : 0);
      if (x % 2 == 0) {
        int pos = 6 - x % 8;
        int code = (groups[key[z]].sel >> (2 - 2 * f)) & 3;
        c.sprite[f][y % 2] = (c.sprite[f][y % 2] & ~(3 << pos)) | (code << pos);
      }
    }
  }
}
// Also let a colour change reassign the pixels that use it. A single
// bitplane edit is unable to introduce a new shade into an unused slot.
// Rank possible ink pairs by their independent effects. Check the joint
// cost of every shortlisted move before modifying either field.
void recode(int idx, bool fore) {
  auto &cell = cells[idx];
  int &which = fore ? cell.fg : cell.bg;
  int size = spans[idx].size();
  assert(size == 8);
  struct Option {
    int ink;
    float price;
  };
  Option top[12];
  float totals[256] = {};
  int other[8], keep[8];
  for (int i = 0; i < size; i++) {
    int z = spans[idx][i];
    auto &g = groups[key[z]];
    int b = selectBg(g, g.sel, cell.bg);
    int same = fore ? b : cell.fg;
    other[i] = same;
    int mask = fore ? 0 : ((g.sel >= 4 ? 240 : 0) | (g.sel % 4 ? 15 : 0));
    keep[i] = mask;
    float c[256], byB[16], byA[16];
    auto e = feature[pairval[z]], h = gradient[z] * 2;
    for (int p = 0; p < 256; p++) {
      auto d = feature[p] - e;
      c[p] = d.dot(h + d) + costHere[z][p] - costHere[z][pairval[z]];
    }
    for (int j = 0; j < 16; j++) {
      byA[j] = c[(mask & 240 ? b & 240 : j * 16) | (same & 15)];
      byB[j] = c[(same & 240) | (mask & 15 ? b & 15 : j)];
    }
    for (int a = 0; a < 16; a++) {
      float left = min(c[same], byA[a]);
      for (int j = 0; j < 16; j++) {
        int p = a * 16 + j;
        totals[p] += min(min(c[(p & ~mask) | (b & mask)], byB[j]), left);
      }
    }
  }
  for (auto &t : top)
    t = {which, 0};
  for (int p = 0; p < 256; p++) {
    if (totals[p] >= top[11].price)
      continue;
    int j = 11;
    while (j > 0 && totals[p] < top[j - 1].price) {
      top[j] = top[j - 1];
      j--;
    }
    top[j] = {p, totals[p]};
  }
  int bestMasks[8], chosen = which;
  Move best;
  for (auto t : top) {
    if (t.price >= 0)
      continue;
    Move step;
    int bits[8];
    for (int i = 0; i < size; i++) {
      int z = spans[idx][i];
      int f = fore ? t.ink : other[i],
          b = fore
                  ? other[i]
                  : (t.ink & ~keep[i]) |
                        (selectBg(groups[key[z]], groups[key[z]].sel, cell.bg) &
                         keep[i]);
      float price = 1e20;
      int selected = 0;
      for (int k = 0; k < 4; k++) {
        int p = pixel(f, b, k);
        Move trial = step;
        trial.add(z, p);
        if (trial.price < price) {
          price = trial.price;
          selected = k;
        }
      }
      bits[i] = selected;
      step.add(z, pixel(f, b, selected));
    }
    if (step.price < best.price - .01) {
      best = step;
      chosen = t.ink;
      copy_n(bits, size, bestMasks);
    }
  }
  if (best.count) {
    which = chosen;
    for (int i = 0; i < size; i++)
      masks[spans[idx][i]] = bestMasks[i];
    best.commit();
  }
}

void refine(const Colour *pal) {
  // MUCSUIFLI Loud colour and temporal tolerances with a stronger spatial
  // filter.
  constexpr float spatial = 0.53f, lum = .085f, chroma = .00055f,
                  density = .45f, limit = 210, fee = 3, time = .998f,
                  tint = 1.12f, cut = .004f, blue = .002f, shadow = .006f,
                  horizontal = .38f, masking = .18f, common = .12f;
  constexpr int count = 20;
  for (int y = 0; y < 4; y++)
    for (int x = 0; x < 4; x++) {
      float g[] = {1, 2.f / 3, 1.f / 6, 0};
      float area = (4 - x) * (4 - y) / 16.f;
      float tight = max(0, 2 - x) * max(0, 2 - y) * .25f;
      float overlap = .45f * tight + .55f * area;
      if (y)
        overlap *= 1.f - horizontal;
      bool center = !x && !y;
      K[y][x] = {center ? 1 : spatial * g[x] * g[y] * (y ? .97f : 1.16f),
                 center ? 1 : time * overlap, area};
    }
  Vec tintScale = {1, sqrtf(.34f * tint), sqrtf(.22f * tint)};
  auto tune = [&](Vec v) {
    return Vec{v.y, v.u * tintScale.u, v.v * tintScale.v};
  };
  for (int i = 0; i < 16; i++) {

    colors[i] = {pal[i].y, pal[i].u, pal[i].v};
  }
  for (int p = 0; p < 256; p++) {
    auto a = colors[p / 16], b = colors[p % 16];
    auto d = a - b;
    float stain = (p % 17 ? 1.f : 0.f) + gap[p] / 45.f +
                  (fabsf(d.u) + fabsf(d.v)) / 230.f;
    feature[p] = {
        tune((a + b) * .5),
        {sqrtf(lum) * d.y, sqrtf(chroma) * d.u, sqrtf(chroma * .72f) * d.v},
        sqrtf(density) * stain};
    weights[p] = gap[p] > limit ? 1e8f
                                : (p % 17 ? fee : 0) +
                                      cut * powf(max(0.f, gap[p] - 53), 2);
    weights[p] += blue * powf(max(0.f, fabsf(d.y + d.v) - 84), 2);
    if (p % 17)
      weights[p] += shadow * powf(max(0.f, 123 - (a.y + b.y) * .5f), 2);
  }

  load();
  for (int z = 0; z < N; z++) {
    float detail = 0, ws = 0;
    for (int i = -2; i <= 2; i++)
      for (int j = -2; j <= 2; j++) {
        if (z % W + i < 0 || z % W + i >= W || z / W + j < 0 || z / W + j >= H)
          continue;
        detail += sqrtf((target[z] - target[z + i + j * W]).norm());
        ws++;
      }
    sensitivity[z] = masking * (1.0f - 1.6f * min(1.0f, detail / (ws * 34)));
    for (int p = 0; p < 256; p++) {
      auto t = feature[p].pulse;
      costHere[z][p] =
          weights[p] + sensitivity[z] * (t.y * t.y + t.u * t.u + t.v * t.v +
                                         min(2000.f, weights[p]));
    }
  }
  mt19937 rng(1701);
  vector<int> dots;
  for (int z = 0; z < N; z++) {
    spreadError(z, feature[pairval[z]] - Error{tune(target[z]), {}, 0});
    dots.push_back(z);
  }

  float history[256] = {};
  for (int i = 0; i < count; i++) {
    // Tax widespread use of the same alternating pair. Estimate
    // area from prior passes and ramp the price to avoid oscillation.
    if (common) {
      int used[256] = {};
      for (int p : pairval) {
        used[p]++;
        used[p / 16 + (p % 16) * 16]++;
      }
      for (int p = 0; p < 256; p++) {
        if (p % 17 == 0)
          continue;
        auto t = feature[p].pulse;
        float gain = common * (t.y * t.y + t.u * t.u + t.v * t.v +
                               min(2000.f, weights[p]));
        float amount = used[p] / (180.f + used[p]);
        float change = .45f * (amount - history[p]);
        history[p] += change;
        extra[p] = gain * change;
      }
      for (int z = 0; z < N; z++)
        for (int p = 0; p < 256; p++)
          costHere[z][p] += extra[p];
    }
    visitOrder(dots, rng);
    for (int z : dots)
      tweakBits(z);
    visitOrder(ids, rng);
    for (int k : ids) {

      recolor(k, i % 2);
      recolor(k, !(i % 2));
      if (i % 2 == 0) {
        recode(k, i % 4);
        recode(k, !(i % 4));
      }
    }
    visitOrder(tiles, rng);
    for (int q : tiles)
      patch(q);
    for (int z : dots) {
      if (z % W > 0)
        tweakBits(z, z - 1);
      if (z >= W)
        tweakBits(z, z - W);
    }
  }

  save();
}
} // namespace loud
