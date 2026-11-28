#include "CorrespondenceFilter.hpp"
#include "test_helpers.hpp"
#include <gtest/gtest.h>

using registration::CorrespondenceFilter;

namespace {
// Floating = grid; target = same grid shifted by +0.2 in x.
struct Fixture {
  FeatureMat floating, target, corrFeatures;
  FacesMat faces;
  VecDynFloat floatFlags, targetFlags, corrFlags;
  Fixture() {
    testutil::make_grid(6, floating, faces);
    target = floating;
    target.col(0).array() += 0.2f;
    floatFlags = VecDynFloat::Ones(floating.rows());
    targetFlags = VecDynFloat::Ones(target.rows());
  }
  void run(CorrespondenceFilter &cf, size_t k) {
    cf.set_parameters(k, 0.99f);
    cf.set_floating_input(&floating, &floatFlags);
    cf.set_target_input(&target, &targetFlags);
    cf.set_output(&corrFeatures, &corrFlags);
    cf.update();
  }
};
} // namespace

TEST(CorrespondenceFilter, NormalizedAffinityRowsSumToOne) {
  Fixture s;
  CorrespondenceFilter cf;
  s.run(cf, 3);

  const SparseMat A = cf.get_affinity();
  ASSERT_EQ(A.rows(), s.floating.rows());
  ASSERT_EQ(A.cols(), s.target.rows());
  const Eigen::VectorXf rowSums = A * Eigen::VectorXf::Ones(A.cols());
  for (int i = 0; i < rowSums.size(); ++i)
    EXPECT_NEAR(rowSums[i], 1.0f, 1e-5f);
  // Exactly k neighbours per floating node, all weights positive.
  EXPECT_EQ(A.nonZeros(), s.floating.rows() * 3);
  for (int k = 0; k < A.outerSize(); ++k)
    for (SparseMat::InnerIterator it(A, k); it; ++it)
      EXPECT_GT(it.value(), 0.0f);
}

TEST(CorrespondenceFilter, UnnormalizedAffinityRowsAreNotUnit) {
  Fixture s;
  CorrespondenceFilter cf;
  cf.set_affinity_normalization(false);
  s.run(cf, 3);

  const SparseMat A = cf.get_affinity();
  const Eigen::VectorXf rowSums = A * Eigen::VectorXf::Ones(A.cols());
  EXPECT_GT((rowSums.array() - 1.0f).abs().maxCoeff(), 1e-2f);
  // Correspondences are still computed from a normalized copy.
  EXPECT_LT((s.corrFeatures.leftCols(3) - s.target.leftCols(3))
                .cwiseAbs()
                .maxCoeff(),
            1.5f);
}

TEST(CorrespondenceFilter, SingleNeighbourOnIdenticalSetsReturnsTarget) {
  Fixture s;
  s.target = s.floating;
  CorrespondenceFilter cf;
  s.run(cf, 1);

  ASSERT_EQ(s.corrFeatures.rows(), s.floating.rows());
  EXPECT_LT((s.corrFeatures - s.target).cwiseAbs().maxCoeff(), 1e-5f);
  EXPECT_EQ(s.corrFlags, VecDynFloat::Ones(s.floating.rows()));
}

TEST(CorrespondenceFilter, ZeroTargetFlagPropagatesToCorrespondingFlag) {
  Fixture s;
  s.target = s.floating;
  s.targetFlags[7] = 0.0f;
  CorrespondenceFilter cf;
  s.run(cf, 1);

  EXPECT_EQ(s.corrFlags[7], 0.0f);
  EXPECT_EQ(s.corrFlags[8], 1.0f);
  for (int i = 0; i < s.corrFlags.size(); ++i)
    EXPECT_TRUE(s.corrFlags[i] == 0.0f || s.corrFlags[i] == 1.0f);
}

TEST(CorrespondenceFilter, FloatingFlagZeroMasksCorrespondingFlag) {
  Fixture s;
  s.target = s.floating;
  s.floatFlags[3] = 0.0f;
  CorrespondenceFilter cf;
  s.run(cf, 1);
  EXPECT_EQ(s.corrFlags[3], 0.0f);
  EXPECT_EQ(s.corrFlags[4], 1.0f);
}
