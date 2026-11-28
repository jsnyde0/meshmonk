#include "ViscoElasticTransformer.hpp"
#include "test_helpers.hpp"
#include <gtest/gtest.h>

using registration::ViscoElasticTransformer;

namespace {
struct Fixture {
  FeatureMat floating, corresponding;
  FacesMat faces;
  VecDynFloat weights, flags;
  Fixture() {
    testutil::make_grid(8, floating, faces);
    corresponding = floating;
    weights = VecDynFloat::Ones(floating.rows());
    flags = VecDynFloat::Ones(floating.rows());
  }
  void run(size_t viscous = 3, size_t elastic = 3) {
    ViscoElasticTransformer t;
    t.set_parameters(6, 3.0f, viscous, elastic);
    t.set_input(&corresponding, &weights, &flags, &faces);
    t.set_output(&floating);
    t.update();
  }
};
} // namespace

TEST(ViscoElasticTransformer, NoForceLeavesFeaturesUnchanged) {
  Fixture s;
  const FeatureMat before = s.floating;
  s.run();
  EXPECT_LT((s.floating - before).cwiseAbs().maxCoeff(), 1e-5f);
}

TEST(ViscoElasticTransformer, UniformOffsetIsFollowedUniformly) {
  Fixture s;
  const FeatureMat before = s.floating;
  const Eigen::RowVector3f shift(0.4f, -0.3f, 0.2f);
  for (int i = 0; i < s.corresponding.rows(); ++i)
    s.corresponding.row(i).head(3) += shift;
  s.run();

  // Smoothing a spatially constant field leaves it constant, so every node
  // moves by (about) the same offset, towards its correspondence.
  const Eigen::RowVector3f first =
      s.floating.row(0).head(3) - before.row(0).head(3);
  EXPECT_GT(first.dot(shift), 0.0f);
  for (int i = 0; i < s.floating.rows(); ++i) {
    const Eigen::RowVector3f d =
        s.floating.row(i).head(3) - before.row(i).head(3);
    EXPECT_LT((d - first).cwiseAbs().maxCoeff(), 1e-4f);
  }
}

TEST(ViscoElasticTransformer, ZeroInlierWeightsFreezeTheMesh) {
  Fixture s;
  const FeatureMat before = s.floating;
  s.corresponding.col(2).array() += 1.0f;
  s.weights.setZero();
  s.run();
  EXPECT_LT((s.floating - before).cwiseAbs().maxCoeff(), 1e-5f);
}

TEST(ViscoElasticTransformer, DeformationStaysFiniteWithUnitNormals) {
  Fixture s;
  for (int i = 0; i < s.corresponding.rows(); ++i)
    s.corresponding(i, 2) += 0.3f * std::sin(0.8f * float(i));
  s.run();
  EXPECT_TRUE(s.floating.allFinite());
  for (int i = 0; i < s.floating.rows(); ++i)
    EXPECT_NEAR(s.floating.row(i).tail(3).norm(), 1.0f, 1e-3f);
}
