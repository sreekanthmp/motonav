// Route line for a small display: turns the route window and the rider's position into pixel lines.
// Header-only and free of Arduino calls, so the same code runs in the firmware and in the PC test
// (firmware/prototype-esp32/test_host/test_route_view.cpp).
//
// The map is "heading up": the rider sits near the bottom centre and the road ahead runs up the screen.
// The heading is taken from the route segment the rider is on, because NavPos carries no heading.
#pragma once

#include <math.h>
#include <stdint.h>

#include "nav_route.h"

namespace motonav {

struct ViewSeg {
  int16_t x0, y0, x1, y1;    // already clipped to the box
};

struct RouteView {
  ViewSeg segs[kRouteMaxPoints];
  uint16_t nSegs;
  bool hasMarker;            // the turn point is inside the box
  int16_t mx, my;
  int16_t meX, meY;          // the rider
  float headingDeg;          // compass heading of the route under the rider, 0 = north
  float offRouteM;           // distance from the rider to the nearest point of the route
  float pxPerM;
};

namespace detail {

// Liang-Barsky: clip the segment to [0, w-1] x [0, h-1]. Returns false when nothing is visible.
inline bool clipSeg(float x0, float y0, float x1, float y1, int w, int h, ViewSeg *out) {
  float t0 = 0.0f, t1 = 1.0f;
  const float dx = x1 - x0, dy = y1 - y0;
  const float p[4] = {-dx, dx, -dy, dy};
  const float q[4] = {x0, (float)(w - 1) - x0, y0, (float)(h - 1) - y0};
  for (int i = 0; i < 4; i++) {
    if (p[i] == 0.0f) {
      if (q[i] < 0.0f) return false;           // parallel to this edge and outside
    } else {
      const float t = q[i] / p[i];
      if (p[i] < 0.0f) {
        if (t > t1) return false;
        if (t > t0) t0 = t;
      } else {
        if (t < t0) return false;
        if (t < t1) t1 = t;
      }
    }
  }
  out->x0 = (int16_t)lroundf(x0 + t0 * dx);
  out->y0 = (int16_t)lroundf(y0 + t0 * dy);
  out->x1 = (int16_t)lroundf(x0 + t1 * dx);
  out->y1 = (int16_t)lroundf(y0 + t1 * dy);
  return true;
}

}  // namespace detail

// Builds the view. `rangeM` is how many metres ahead of the rider fit on the screen.
// Returns false when the route has no usable segment.
inline bool buildRouteView(const RouteWindow &w, int32_t latE6, int32_t lonE6, float distToManeuverM, float rangeM,
                           int boxW, int boxH, RouteView *out) {
  out->nSegs = 0;
  out->hasMarker = false;
  if (w.count < 2 || rangeM < 1.0f || boxW < 8 || boxH < 16) return false;

  const float kMPerE6 = 0.1111949f;                               // metres per 1e-6 degree of latitude
  const float cosLat = cosf((float)latE6 * 1e-6f * 0.017453293f);

  float e[kRouteMaxPoints], n[kRouteMaxPoints];                   // metres east / north of the rider
  for (uint16_t i = 0; i < w.count; i++) {
    e[i] = (float)(w.lonE6[i] - lonE6) * kMPerE6 * cosLat;
    n[i] = (float)(w.latE6[i] - latE6) * kMPerE6;
  }

  // Nearest point on the route (segment projection).
  int best = -1;
  float bestD2 = 0, bestT = 0, qe = 0, qn = 0;
  for (uint16_t i = 0; i + 1 < w.count; i++) {
    const float de = e[i + 1] - e[i], dn = n[i + 1] - n[i];
    const float len2 = de * de + dn * dn;
    if (len2 < 0.25f) continue;                                   // shorter than 0.5 m: skip
    float t = -(e[i] * de + n[i] * dn) / len2;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    const float pe = e[i] + t * de, pn = n[i] + t * dn;
    const float d2 = pe * pe + pn * pn;
    if (best < 0 || d2 < bestD2) {
      best = (int)i;
      bestD2 = d2;
      bestT = t;
      qe = pe;
      qn = pn;
    }
  }
  if (best < 0) return false;
  (void)bestT;

  const float he = e[best + 1] - e[best], hn = n[best + 1] - n[best];
  const float theta = atan2f(he, hn);                             // compass heading, 0 = north, clockwise
  out->headingDeg = theta * 57.29578f;
  out->offRouteM = sqrtf(bestD2);

  const float sn = sinf(theta), cs = cosf(theta);
  const float cx = (float)(boxW / 2), cy = (float)(boxH - 10);
  const float scale = ((float)boxH - 12.0f) / rangeM;
  out->pxPerM = scale;
  out->meX = (int16_t)cx;
  out->meY = (int16_t)cy;

  auto px = [&](float pe, float pn, float *x, float *y) {
    const float u = pe * cs - pn * sn;                            // to the rider's right
    const float v = pe * sn + pn * cs;                            // ahead of the rider
    *x = cx + u * scale;
    *y = cy - v * scale;
  };

  // The line ahead: from the nearest point on the route to the end of the window.
  float px0, py0, px1, py1;
  px(qe, qn, &px0, &py0);
  float prevE = qe, prevN = qn;
  float travelled = 0.0f;
  bool marked = false;
  for (uint16_t i = (uint16_t)best + 1; i < w.count; i++) {
    px(e[i], n[i], &px1, &py1);
    ViewSeg s;
    if (detail::clipSeg(px0, py0, px1, py1, boxW, boxH, &s)) out->segs[out->nSegs++] = s;

    const float segLen = sqrtf((e[i] - prevE) * (e[i] - prevE) + (n[i] - prevN) * (n[i] - prevN));
    if (!marked && distToManeuverM >= 0.0f && travelled + segLen >= distToManeuverM && segLen > 0.0f) {
      const float t = (distToManeuverM - travelled) / segLen;
      float mx, my;
      px(prevE + (e[i] - prevE) * t, prevN + (n[i] - prevN) * t, &mx, &my);
      if (mx >= 0 && mx <= boxW - 1 && my >= 0 && my <= boxH - 1) {
        out->hasMarker = true;
        out->mx = (int16_t)lroundf(mx);
        out->my = (int16_t)lroundf(my);
      }
      marked = true;
    }
    travelled += segLen;
    prevE = e[i];
    prevN = n[i];
    px0 = px1;
    py0 = py1;
  }
  return true;
}

}  // namespace motonav
