#include "InlierDetector.hpp"
#include "test_helpers.hpp"
#include <gtest/gtest.h>

using registration::InlierDetector;

namespace {
struct Fixture {
  FeatureMat floating, corresponding;
  testutil::FacesMat faces;
  VecDynFloat flags, prob;
  Fixture() {
    testutil::make_grid(5, floating, faces);
    corresponding = floating;
    flags = VecDynFloat::Ones(floating.rows());
    prob = VecDynFloat::Zero(floating.rows());
  }
  void run(bool useOrientation) {
    InlierDetector d;
    d.set_input(&floating, &corresponding, &flags);
    d.set_output(&prob);
    d.set_parameters(3.0f, useOrientation);
    d.update();
  }
};
} // namespace

TEST(InlierDetector, WeightsAreWithinZeroOne) {
  Fixture s;
  s.corresponding.col(0).array() += 0.05f;
  s.corresponding.row(4).head(3) += Eigen::RowVector3f(8.f, 0.f, 0.f);
  s.run(true);
  ASSERT_EQ(s.prob.size(), s.floating.rows());
  for (int i = 0; i < s.prob.size(); ++i) {
    EXPECT_GE(s.prob[i], 0.0f);
    EXPECT_LE(s.prob[i], 1.0f);
  }
}

TEST(InlierDetector, DistantCorrespondenceGetsLowerWeightThanCloseOnes) {
  Fixture s;
  s.corresponding.col(0).array() += 0.02f;
  s.corresponding.row(4).head(3) += Eigen::RowVector3f(8.f, 0.f, 0.f);
  s.run(false);
  for (int i = 0; i < s.prob.size(); ++i) {
    if (i == 4)
      continue;
    EXPECT_GT(s.prob[i], 0.5f);
    EXPECT_LT(s.prob[4], s.prob[i]);
  }
  EXPECT_LT(s.prob[4], 0.01f);
}

TEST(InlierDetector, ZeroCorrespondingFlagForcesZeroWeight) {
  Fixture s;
  s.flags[2] = 0.0f;
  s.run(true);
  EXPECT_EQ(s.prob[2], 0.0f);
  EXPECT_GT(s.prob[3], 0.5f);
}

TEST(InlierDetector, OrientationTermDownweightsFlippedNormals) {
  Fixture s;
  s.corresponding.row(6).tail(3) *= -1.0f;
  s.run(true);
  EXPECT_NEAR(s.prob[6], 0.0f, 1e-6f);
  EXPECT_GT(s.prob[7], 0.5f);
}
