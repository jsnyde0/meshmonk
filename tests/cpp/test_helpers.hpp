#ifndef MESHMONK_TEST_HELPERS_HPP
#define MESHMONK_TEST_HELPERS_HPP

#include "meshmonk/global.hpp"
#include <Eigen/Dense>

namespace testutil {

using FeatureMat = Eigen::Matrix<float, Eigen::Dynamic, 6>;
using FacesMat = Eigen::Matrix<int, Eigen::Dynamic, 3>;

// n x n vertex grid in the z=0 plane, unit spacing, normals +z, with the
// regular triangulation (2 triangles per cell).
inline void make_grid(int n, FeatureMat &features, FacesMat &faces) {
  features.resize(n * n, 6);
  for (int y = 0; y < n; ++y) {
    for (int x = 0; x < n; ++x) {
      features.row(y * n + x) << float(x), float(y), 0.f, 0.f, 0.f, 1.f;
    }
  }
  faces.resize(2 * (n - 1) * (n - 1), 3);
  int f = 0;
  for (int y = 0; y < n - 1; ++y) {
    for (int x = 0; x < n - 1; ++x) {
      const int a = y * n + x, b = a + 1, c = a + n, d = c + 1;
      faces.row(f++) << a, b, d;
      faces.row(f++) << a, d, c;
    }
  }
}

} // namespace testutil

#endif
