// Both black modes refit only the region covered by the expanded underlay.
// A split sprite uses its own ink for black. With a separate mask, try
// all 14 adjacent mask/underlay assignments before writing the best one.
using RGBPalette = array<array<int, 3>, 16>;
struct Surround {
  int mask, wide;
  int start() const { return 24 * min(mask, wide); }

  int colour(const Cell &c, int f, int j, int code, int strip, int bit) const {
    int screen = c.screen[f][j];
    if (bit)
      return screen >> 4;
    if (!code)
      return screen & 15;
    if (strip < 0 && code == 2)
      return 0;
    return ink[f][c.y + j][code == 2 ? strip + 2 : code / 2];
  }

  double adapt(const Colour *pal, bool write,
               const RGBPalette *split = nullptr) const {
    int end = start() + (split ? 24 : 48);
    int strip = split ? -1 : wide;
    double total = 0;
    int rows = useLoud ? 1 : 2;
    for (int y = 0; y < H; y += rows) {
      for (int x = start(); x < end; x += 4) {
        Cell &c = cells[y / 2][x / 8];
        float best = 1e30f;
        int code = 0, bits = 0;
        for (int sc = 0; sc < 16; sc++) {
          float sum = 0;
          int trial = 0;
          for (int i = 0; i < 4 * rows; i++) {
            int j = y % 2 + i / 4, offset = x % 8 + i % 4;
            int old[2];
            for (int f : {0, 1}) {
              int s =
                  c.sprite[f][useLoud ? j : 0] >> (6 - 2 * (offset / 2)) & 3;
              old[f] =
                  colour(c, f, j, s, x / 24, c.bitmap[f][j] & (128 >> offset));
            }
            float low = 1e30f;
            int selected = 0;
            for (int k = 0; k < 4; k++) {
              int a = colour(c, 0, j, sc / 4, strip, k & 2);
              int b = colour(c, 1, j, sc % 4, strip, k & 1);
              if (useLoud && loud::gap[16 * a + b] > 210)
                continue;
              float loss;
              if (split) {
                const auto &rgb = *split;
                // Weight the two-field mean four times as strongly as
                // the change in field difference.
                loss = 0;
                for (int channel = 0; channel < 3; channel++) {
                  int p = rgb[a][channel] - rgb[old[0]][channel];
                  int q = rgb[b][channel] - rgb[old[1]][channel];
                  loss += 4 * (p + q) * (p + q) + (p - q) * (p - q);
                }
              } else {
                auto p = pal[a] - pal[old[0]], q = pal[b] - pal[old[1]];
                loss = (p + q).norm() + .2f * (p - q).norm();
              }
              if (loss < low) {
                low = loss;
                selected = k;
              }
            }
            sum += low;
            trial |= selected << (2 * i);
          }
          if (sum < best) {
            best = sum;
            code = sc;
            bits = trial;
          }
        }
        if (best >= 1e30f)
          return 1e30;
        total += best;
        if (!write)
          continue;
        for (int f : {0, 1}) {
          int shift = 2 - 2 * f;
          int sample = (code >> shift) & 3;
          // Duplicate the selector in the logical layout. The packer
          // stores it only once in the expanded physical sprite.
          auto &s = c.sprite[f][y % 2];
          int pos = 4 - x % 8;
          s = (s & ~(15 << pos)) | ((5 * sample) << pos);
          for (int i = 0; i < 4 * rows; i++) {
            auto &b = c.bitmap[f][y % 2 + i / 4];
            int flag = 128 >> (x % 8 + i % 4);
            b = (b & ~flag) | (((bits >> (2 * i + 1 - f)) & 1) * flag);
          }
        }
      }
    }
    return total;
  }
};
