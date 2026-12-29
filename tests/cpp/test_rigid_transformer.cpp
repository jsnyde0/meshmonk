#include "RigidTransformer.hpp"
#include "test_helpers.hpp"
#include <gtest/gtest.h>

using registration::RigidTransformer;

namespace {

// Deterministic, non-degenerate point cloud with unit normals.
// Positions are centred on the mean of rows [skip, n).
FeatureMat make_cloud(int n, int skip = 0) {
  FeatureMat f(n, 6);
  for (int i = 0; i < n; ++i) {
    const float t = 0.7f * float(i);
    f.row(i) << std::sin(t) * 3.f + 0.1f * i, std::cos(1.3f * t) * 2.f,
        std::sin(2.1f * t) + 0.05f * i * i / n, 0.f, 0.f, 1.f;
  }
  const Eigen::RowVector3f mean =
      f.block(skip, 0, n - skip, 3).colwise().mean();
  f.leftCols(3).rowwise() -= mean;
  return f;
}

Eigen::Matrix3f rotation() {
  return (Eigen::AngleAxisf(0.6f, Eigen::Vector3f(1, 2, 3).normalized()))
      .toRotationMatrix();
}

FeatureMat transformed(const FeatureMat &in, float scale,
                       const Eigen::Matrix3f &R, const Eigen::Vector3f &t) {
  FeatureMat out = in;
  for (int i = 0; i < in.rows(); ++i) {
    out.row(i).head(3) =
        (scale * R * in.row(i).head(3).transpose() + t).transpose();
  }
  return out;
}

// Runs the transformer on `original` towards `target` and returns the result.
FeatureMat fit(const FeatureMat &original, const FeatureMat &target,
               const VecDynFloat &weights, bool scaling,
               Eigen::Matrix4f *T = nullptr) {
  FeatureMat floating = original;
  RigidTransformer rt;
  rt.set_input(&target, &weights);
  rt.set_output(&floating);
  rt.set_parameters(scaling);
  rt.update();
  if (T)
    *T = rt.get_transformation();
  return floating;
}

} // namespace

TEST(RigidTransformer, RecoversKnownRotationOnCentredCloud) {
  const FeatureMat original = make_cloud(40);
  const Eigen::Matrix3f R = rotation();
  const FeatureMat target =
      transformed(original, 1.f, R, Eigen::Vector3f::Zero());
  const VecDynFloat weights = VecDynFloat::Ones(original.rows());

  Eigen::Matrix4f T;
  const FeatureMat floating = fit(original, target, weights, false, &T);

  EXPECT_LT((floating.leftCols(3) - target.leftCols(3)).cwiseAbs().maxCoeff(),
            1e-3f);
  EXPECT_LT((T.topLeftCorner(3, 3) - R).cwiseAbs().maxCoeff(), 1e-4f);
  EXPECT_LT(T.topRightCorner(3, 1).cwiseAbs().maxCoeff(), 1e-3f);
}

TEST(RigidTransformer, RecoversPureTranslation) {
  FeatureMat original = make_cloud(40);
  original.leftCols(3).rowwise() += Eigen::RowVector3f(4.f, -1.f, 2.f);
  const Eigen::Vector3f t(1.f, -2.f, 0.5f);
  const FeatureMat target =
      transformed(original, 1.f, Eigen::Matrix3f::Identity(), t);
  const VecDynFloat weights = VecDynFloat::Ones(original.rows());

  Eigen::Matrix4f T;
  const FeatureMat floating = fit(original, target, weights, false, &T);

  EXPECT_LT((floating.leftCols(3) - target.leftCols(3)).cwiseAbs().maxCoeff(),
            1e-3f);
  EXPECT_LT((T.topLeftCorner(3, 3) - Eigen::Matrix3f::Identity())
                .cwiseAbs()
                .maxCoeff(),
            1e-4f);
  EXPECT_LT((T.topRightCorner(3, 1) - t).cwiseAbs().maxCoeff(), 1e-3f);
}

TEST(RigidTransformer, RotatesNormalsWithoutTranslatingThem) {
  const FeatureMat original = make_cloud(40);
  const Eigen::Matrix3f R = rotation();
  const FeatureMat target =
      transformed(original, 1.f, R, Eigen::Vector3f(5.f, 5.f, 5.f));
  const VecDynFloat weights = VecDynFloat::Ones(original.rows());
  const FeatureMat floating = fit(original, target, weights, false);

  const Eigen::Vector3f expectedNormal = R * Eigen::Vector3f(0, 0, 1);
  for (int i = 0; i < floating.rows(); ++i) {
    EXPECT_LT((floating.row(i).tail(3).transpose() - expectedNormal)
                  .cwiseAbs()
                  .maxCoeff(),
              1e-4f);
  }
}

TEST(RigidTransformer, RecoversUniformScaleWhenScalingEnabled) {
  const FeatureMat original = make_cloud(40);
  const FeatureMat target =
      transformed(original, 1.5f, rotation(), Eigen::Vector3f::Zero());
  const VecDynFloat weights = VecDynFloat::Ones(original.rows());

  const FeatureMat scaled = fit(original, target, weights, true);
  EXPECT_LT((scaled.leftCols(3) - target.leftCols(3)).cwiseAbs().maxCoeff(),
            2e-3f);

  // Without scaling the same input cannot be matched, so the flag really
  // switches scale estimation.
  const FeatureMat unscaled = fit(original, target, weights, false);
  EXPECT_GT((unscaled.leftCols(3) - target.leftCols(3)).cwiseAbs().maxCoeff(),
            0.5f);
}

TEST(RigidTransformer, ZeroWeightCorrespondencesAreIgnored) {
  // Centre on rows [5, 40) so the weighted centroid (rows 0-4 have weight 0)
  // is exactly the origin.
  const FeatureMat original = make_cloud(40, /*skip=*/5);
  const Eigen::Matrix3f R = rotation();
  FeatureMat target = transformed(original, 1.f, R, Eigen::Vector3f::Zero());
  VecDynFloat weights = VecDynFloat::Ones(original.rows());
  for (int i = 0; i < 5; ++i) {
    target.row(i).head(3) += Eigen::RowVector3f(50.f, -40.f, 30.f);
    weights[i] = 0.f;
  }

  Eigen::Matrix4f T;
  (void)fit(original, target, weights, false, &T);
  EXPECT_LT((T.topLeftCorner(3, 3) - R).cwiseAbs().maxCoeff(), 1e-3f);
  EXPECT_LT(T.topRightCorner(3, 1).cwiseAbs().maxCoeff(), 1e-2f);
}

// Off-centre cloud, rotation and translation together: the closed-form fit is
// x' = sR x + t, so one step must recover it (mm-85l).
TEST(RigidTransformer, RecoversRotationPlusTranslation) {
  FeatureMat original = make_cloud(40);
  original.leftCols(3).rowwise() += Eigen::RowVector3f(4.f, -1.f, 2.f);
  const Eigen::Matrix3f R = rotation();
  const Eigen::Vector3f t(1.f, -2.f, 0.5f);
  const FeatureMat target = transformed(original, 1.f, R, t);
  const VecDynFloat weights = VecDynFloat::Ones(original.rows());
  Eigen::Matrix4f T;
  const FeatureMat floating = fit(original, target, weights, false, &T);
  EXPECT_LT((floating.leftCols(3) - target.leftCols(3)).cwiseAbs().maxCoeff(),
            1e-3f);
  EXPECT_LT((T.topLeftCorner(3, 3) - R).cwiseAbs().maxCoeff(), 1e-4f);
  EXPECT_LT((T.topRightCorner(3, 1) - t).cwiseAbs().maxCoeff(), 1e-3f);
}

TEST(RigidTransformer, RecoversScaleRotationPlusTranslation) {
  FeatureMat original = make_cloud(40);
  original.leftCols(3).rowwise() += Eigen::RowVector3f(4.f, -1.f, 2.f);
  const Eigen::Matrix3f R = rotation();
  const Eigen::Vector3f t(1.f, -2.f, 0.5f);
  const FeatureMat target = transformed(original, 1.5f, R, t);
  const VecDynFloat weights = VecDynFloat::Ones(original.rows());
  Eigen::Matrix4f T;
  const FeatureMat floating = fit(original, target, weights, true, &T);
  EXPECT_LT((floating.leftCols(3) - target.leftCols(3)).cwiseAbs().maxCoeff(),
            2e-3f);
  EXPECT_LT((T.topLeftCorner(3, 3) - 1.5f * R).cwiseAbs().maxCoeff(), 1e-3f);
  EXPECT_LT((T.topRightCorner(3, 1) - t).cwiseAbs().maxCoeff(), 2e-3f);
}
