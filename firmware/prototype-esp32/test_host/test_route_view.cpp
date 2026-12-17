// PC test for the route-line projection (src/route_view.h). No ESP32 needed:
//   g++ -std=c++17 -Wall -Wextra -I ../../../protocol -I ../src test_route_view.cpp -o test_route_view && ./test_route_view

#include <stdio.h>
#include <stdlib.h>

#include "route_view.h"

static int g_failures = 0, g_checks = 0;
#define CHECK(cond)                                                  \
  do {                                                               \
    g_checks++;                                                      \
    if (!(cond)) {                                                   \
      g_failures++;                                                  \
      printf("FAIL line %d: %s\n", __LINE__, #cond);                 \
    }                                                                \
  } while (0)

using namespace motonav;

static const int W = 64, H = 48;
static const float RANGE = 300.0f;
static const int32_t LAT0 = 12000000, LON0 = 77000000;
static const float M_PER_E6 = 0.1111949f;

// metres north / east of (LAT0, LON0) as E6 degrees
static int32_t north(float m) { return LAT0 + (int32_t)lroundf(m / M_PER_E6); }
static int32_t east(float m) { return LON0 + (int32_t)lroundf(m / (M_PER_E6 * cosf(12.0f * 0.017453293f))); }

static RouteWindow make(const float *eastM, const float *northM, int n) {
  RouteWindow w;
  memset(&w, 0, sizeof(w));
  w.routeId = 1;
  w.count = (uint16_t)n;
  for (int i = 0; i < n; i++) {
    w.latE6[i] = north(northM[i]);
    w.lonE6[i] = east(eastM[i]);
  }
  return w;
}

static bool near(int a, int b, int tol) { return abs(a - b) <= tol; }

int main() {
  RouteView v;

  // 1. Straight north, rider at the start, heading ~0: the line runs straight up from the rider to the top edge.
  {
    float e[] = {0, 0}, n[] = {0, 1000};
    RouteWindow w = make(e, n, 2);
    CHECK(buildRouteView(w, north(0), east(0), 500, RANGE, W, H, &v));
    CHECK(fabsf(v.headingDeg) < 1.0f);
    CHECK(v.nSegs == 1);
    CHECK(near(v.segs[0].x0, v.meX, 1) && near(v.segs[0].x1, v.meX, 1));
    CHECK(near(v.segs[0].y0, v.meY, 1));
    CHECK(v.segs[0].y1 == 0);                                     // clipped at the top edge
    CHECK(v.offRouteM < 1.0f);
    CHECK(!v.hasMarker);                                          // 500 m is beyond the top of a 300 m view
  }

  // 2. Same road driven eastwards: after rotation it still runs straight up.
  {
    float e[] = {0, 1000}, n[] = {0, 0};
    RouteWindow w = make(e, n, 2);
    CHECK(buildRouteView(w, north(0), east(0), 500, RANGE, W, H, &v));
    CHECK(fabsf(v.headingDeg - 90.0f) < 1.0f);
    CHECK(near(v.segs[0].x1, v.meX, 1));
    CHECK(v.segs[0].y1 == 0);
  }

  // 3. Southbound: heading 180, still straight up.
  {
    float e[] = {0, 0}, n[] = {1000, 0};
    RouteWindow w = make(e, n, 2);
    CHECK(buildRouteView(w, north(1000), east(0), 500, RANGE, W, H, &v));
    CHECK(fabsf(fabsf(v.headingDeg) - 180.0f) < 1.0f);
    CHECK(near(v.segs[0].x1, v.meX, 1));
    CHECK(v.segs[0].y1 == 0);
  }

  // 4. Right turn: north 100 m, then east. The line bends to the right of the rider, and the marker sits at the corner.
  {
    float e[] = {0, 0, 300}, n[] = {0, 100, 100};
    RouteWindow w = make(e, n, 3);
    CHECK(buildRouteView(w, north(0), east(0), 100, RANGE, W, H, &v));
    CHECK(v.nSegs == 2);
    CHECK(v.segs[1].x1 > v.segs[1].x0 + 5);                       // second leg goes right
    CHECK(v.hasMarker);
    CHECK(near(v.mx, v.meX, 1));
    const int expectY = v.meY - (int)lroundf(100.0f * v.pxPerM);
    CHECK(near(v.my, expectY, 1));
  }

  // 5. Left turn goes left.
  {
    float e[] = {0, 0, -300}, n[] = {0, 100, 100};
    RouteWindow w = make(e, n, 3);
    CHECK(buildRouteView(w, north(0), east(0), 100, RANGE, W, H, &v));
    CHECK(v.segs[1].x1 < v.segs[1].x0 - 5);
  }

  // 6. Rider 50 m east of a north-south road: the road appears to the left and offRouteM is about 50.
  {
    float e[] = {0, 0}, n[] = {-500, 500};
    RouteWindow w = make(e, n, 2);
    CHECK(buildRouteView(w, north(0), east(50), 100, RANGE, W, H, &v));
    CHECK(fabsf(v.offRouteM - 50.0f) < 2.0f);
    CHECK(v.segs[0].x0 < v.meX - 5 || v.nSegs == 0);
  }

  // 7. The part of the route already behind the rider is not drawn.
  {
    float e[] = {0, 0, 0}, n[] = {-200, 0, 400};
    RouteWindow w = make(e, n, 3);
    CHECK(buildRouteView(w, north(100), east(0), 500, RANGE, W, H, &v));
    for (int i = 0; i < v.nSegs; i++) CHECK(v.segs[i].y0 <= v.meY + 1 && v.segs[i].y1 <= v.meY + 1);
  }

  // 8. Every output point is inside the box, even for a route that wanders far outside it.
  {
    float e[] = {0, 3000, -3000, 0}, n[] = {0, 3000, 6000, 9000};
    RouteWindow w = make(e, n, 4);
    CHECK(buildRouteView(w, north(0), east(0), 2000, RANGE, W, H, &v));
    for (int i = 0; i < v.nSegs; i++) {
      CHECK(v.segs[i].x0 >= 0 && v.segs[i].x0 < W && v.segs[i].x1 >= 0 && v.segs[i].x1 < W);
      CHECK(v.segs[i].y0 >= 0 && v.segs[i].y0 < H && v.segs[i].y1 >= 0 && v.segs[i].y1 < H);
    }
  }

  // 9. Bad input is rejected: a single point, all points equal, nonsense range.
  {
    float e[] = {0, 0}, n[] = {0, 0};
    RouteWindow w = make(e, n, 2);
    CHECK(!buildRouteView(w, north(0), east(0), 10, RANGE, W, H, &v));
    w.count = 1;
    CHECK(!buildRouteView(w, north(0), east(0), 10, RANGE, W, H, &v));
    float e2[] = {0, 0}, n2[] = {0, 100};
    RouteWindow w2 = make(e2, n2, 2);
    CHECK(!buildRouteView(w2, north(0), east(0), 10, 0.0f, W, H, &v));
  }

  printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures ? 1 : 0;
}
