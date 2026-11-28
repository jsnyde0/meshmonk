#include "Downsampler.hpp"
#include "test_helpers.hpp"
#include <gtest/gtest.h>
#include <set>

using registration::Downsampler;

namespace {
struct Result {
  FeatureMat features;
  FacesMat faces;
  VecDynFloat flags;
  VecDynInt indices;
};

Result run(const FeatureMat &f, const FacesMat &faces, float ratio) {
  Result r;
  VecDynFloat flags = VecDynFloat::Ones(f.rows());
  Downsampler d;
  d.set_input(&f, &faces, &flags);
  d.set_output(r.features, r.faces, r.flags, r.indices);
  d.set_parameters(ratio);
  d.update();
  return r;
}
} // namespace

TEST(Downsampler, ReducesVertexCountAndKeepsOutputsConsistent) {
  FeatureMat f;
  FacesMat faces;
  testutil::make_grid(12, f, faces);
  const Result r = run(f, faces, 0.5f);

  EXPECT_LT(r.features.rows(), f.rows());
  EXPECT_GT(r.features.rows(), 0);
  EXPECT_EQ(r.flags.size(), r.features.rows());
  EXPECT_EQ(r.indices.size(), r.features.rows());
  EXPECT_GT(r.faces.rows(), 0);
  EXPECT_GE(r.faces.minCoeff(), 0);
  EXPECT_LT(r.faces.maxCoeff(), r.features.rows());
}

TEST(Downsampler, OriginalIndicesAreUniqueValidAndMapToSameVertex) {
  FeatureMat f;
  FacesMat faces;
  testutil::make_grid(12, f, faces);
  const Result r = run(f, faces, 0.5f);

  std::set<int> seen;
  for (int i = 0; i < r.indices.size(); ++i) {
    const int orig = r.indices[i];
    ASSERT_GE(orig, 0);
    ASSERT_LT(orig, f.rows());
    EXPECT_TRUE(seen.insert(orig).second) << "duplicate original index";
    // Half-edge collapse removes vertices without moving survivors.
    EXPECT_LT((r.features.row(i).head(3) - f.row(orig).head(3))
                  .cwiseAbs()
                  .maxCoeff(),
              1e-5f);
  }
}

TEST(Downsampler, BoundaryVerticesAreLocked) {
  FeatureMat f;
  FacesMat faces;
  testutil::make_grid(12, f, faces);
  const Result r = run(f, faces, 0.9f);

  std::set<int> kept;
  for (int i = 0; i < r.indices.size(); ++i)
    kept.insert(r.indices[i]);
  const int n = 12;
  for (int y = 0; y < n; ++y) {
    for (int x = 0; x < n; ++x) {
      if (x == 0 || y == 0 || x == n - 1 || y == n - 1) {
        EXPECT_TRUE(kept.count(y * n + x)) << "boundary vertex removed";
      }
    }
  }
}

TEST(Downsampler, ZeroRatioKeepsAllVertices) {
  FeatureMat f;
  FacesMat faces;
  testutil::make_grid(8, f, faces);
  const Result r = run(f, faces, 0.0f);
  EXPECT_EQ(r.features.rows(), f.rows());
  EXPECT_EQ(r.faces.rows(), faces.rows());
}
