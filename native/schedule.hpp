// Greedily split the most valuable interval at a free STX. Prefix sums
// allow every legal split of every register to be compared in one pass.
void chooseSchedule(int phase, const vector<Segment> &initial) {
  bool freeSlot[100] = {};
  for (auto s : initial)
    if (s.phase == phase && s.start)
      freeSlot[s.start / 2] = true;
  double cost[10][101][16] = {};
  for (int r = 0; r < 10; r++) {
    int first = r < 2 ? 0 : 3 * (r - 2), last = r < 2 ? 24 : first + 3;
    for (int y = 0; y < 100; y++) {
      auto &c = ink[phase][2 * y][r];
      int save = c;
      for (int k = 0; k < 16; k++) {
        c = k;
        double v = cost[r][y][k];
        for (int x = first; x < last; x++)
          v += cells[y][x].score();
        cost[r][y + 1][k] = v;
      }
      c = save;
    }
  }
  struct Range {
    int r, start, end;
    double loss;
  };
  auto best = [&](int r, int a, int b) {
    Range s{r, a, b, 1e30};
    for (int k = 0; k < 16; k++) {
      double v = cost[r][b][k] - cost[r][a][k];
      if (v < s.loss)
        s = {r, a, b, v};
    }
    return s;
  };
  vector<Range> spans;
  for (int r = 0; r < 10; r++)
    spans.push_back(best(r, 0, 100));
  while (true) {
    double gain = 0.01;
    int index = -1;
    Range left{}, right{};
    for (int i = 0; i < int(spans.size()); i++) {
      auto s = spans[i];
      for (int y = s.start + 1; y < s.end; y++)
        if (freeSlot[y]) {
          auto a = best(s.r, s.start, y), b = best(s.r, y, s.end);
          if (s.loss - a.loss - b.loss > gain) {
            gain = s.loss - a.loss - b.loss;
            index = i;
            left = a;
            right = b;
          }
        }
    }
    if (index < 0)
      break;
    freeSlot[right.start] = false;
    spans[index] = left;
    spans.push_back(right);
  }
  // Refit against the other updated registers to account for shared inks.
  for (auto s : spans)
    Segment{phase, s.r, 2 * s.start, 2 * s.end}.optimize();
}
