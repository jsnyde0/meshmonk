#ifndef INLIERDETECTOR_HPP
#define INLIERDETECTOR_HPP

#include "meshmonk/global.hpp"
#include <Eigen/Dense>
#include <iostream>
#include <map>
#include <stdio.h>

typedef Eigen::Matrix<float, Eigen::Dynamic, registration::NUM_FEATURES>
    FeatureMat; // matrix Mx6 of type float
typedef Eigen::Matrix<float, 1, registration::NUM_FEATURES>
    FeatureVec; // matrix Mx6 of type float
typedef Eigen::Vector3f Vec3Float;

namespace registration {

class InlierDetector {
  /*
  # GOAL
  Determine which elements are inliers ('normal') and which are outliers
  ('abnormal'). There are different ways to to that, but they should all
  result in a scalar assigmnent that represents the probability of an element
  being an inlier.

  # INPUTS
  -_inFeatures
  -_inCorrespondingFeatures
  -_inCorrespondingFlags

  # PARAMETERS
  -_kappa(=3): Mahalanobis distance that determines cut-off in- vs outliers
  -_minimalSigma(=0.1), _maximalSigma(=10): bounds on sigma, in mesh units

  # OUTPUTS
  -_ioProbability

  # RETURNS
  */

private:
  // # Inputs
  const FeatureMat *_inFeatures = NULL;
  const FeatureMat *_inCorrespondingFeatures = NULL;
  const VecDynFloat *_inCorrespondingFlags = NULL;

  // # Outputs
  VecDynFloat *_ioProbability = NULL;

  // # User Parameters
  float _kappa = 3.0;
  bool _useOrientation = true;
  float _minimalSigma = 0.1f;
  float _maximalSigma = 10.0f;

  // # Internal variables
  size_t _numElements;
  bool _warnedSigmaClamp = false; // warn once per detector, not per iteration
  void _warn_if_clamp_rejects_most();

protected:
public:
  void set_input(const FeatureMat *const inFeatures,
                 const FeatureMat *const inCorrespondingFeatures,
                 const VecDynFloat *const inCorrespondingFlags);
  void set_output(VecDynFloat *const _ioProbability);
  void set_parameters(const float kappa, const bool useOrientation,
                      const float minimalSigma = 0.1f,
                      const float maximalSigma = 10.0f);
  void update();
};

} // namespace registration

#endif
