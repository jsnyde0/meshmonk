#ifndef RIGIDREGISTRATION_HPP
#define RIGIDREGISTRATION_HPP

#include "CorrespondenceFilter.hpp"
#include "InlierDetector.hpp"
#include "RigidTransformer.hpp"
#include "SymmetricCorrespondenceFilter.hpp"
#include "meshmonk/global.hpp"
#include <Eigen/Dense>
#include <memory.h>
#include <stdio.h>
#include <time.h>

typedef Eigen::Matrix<float, Eigen::Dynamic, registration::NUM_FEATURES>
    FeatureMat; // matrix Mx6 of type float
typedef Eigen::Matrix4f Mat4Float;

namespace registration {

class RigidRegistration {
  /*
  # GOAL
  This class performs icp-based rigid registration between two oriented
  pointclouds.

  # INPUTS
  -ioFloatingFeatures
  -inTargetFeatures
  -inFloatingFlags
  -inTargetFlags

  # OUTPUT
  Results are written in place to ioFloatingFeatures; see get_transformation().
  Parameters: see set_parameters().
  */

public:
  void set_input(FeatureMat *const ioFloatingFeatures,
                 const FeatureMat *const inTargetFeatures,
                 const VecDynFloat *const inFloatingFlags,
                 const VecDynFloat *const inTargetFlags);
  void set_parameters(bool symmetric, size_t numNeighbours, float flagThreshold,
                      bool equalizePushPull, float kappaa,
                      bool inlierUseOrientation, size_t numIterations,
                      bool useScaling, float inlierSigmaMin = 0.1f,
                      float inlierSigmaMax = 10.0f);
  Mat4Float get_transformation() const { return _transformationMatrix; }

  void update();

protected:
private:
  // # Inputs/Outputs
  FeatureMat *_ioFloatingFeatures = NULL;
  const FeatureMat *_inTargetFeatures = NULL;
  const VecDynFloat *_inFloatingFlags = NULL;
  const VecDynFloat *_inTargetFlags = NULL;

  // # User Parameters
  // ## Correspondences
  bool _symmetric = true;
  size_t _numNeighbours = 3;
  float _flagThreshold = 0.9f;
  bool _equalizePushPull = false;
  // ## Inliers
  float _kappaa = 3.0;
  float _inlierSigmaMin = 0.1f;
  float _inlierSigmaMax = 10.0f;
  bool _inlierUseOrientation = true;
  // ## Transformation
  size_t _numIterations = 10;
  bool _useScaling = false;

  // # Internal Data structures
  Mat4Float _transformationMatrix = Mat4Float::Identity();

  // # Internal Parameters

  // # Internal functions
};

} // namespace registration

#endif // RIGIDREGISTRATION_HPP
