#ifndef NONRIGIDREGISTRATION_HPP
#define NONRIGIDREGISTRATION_HPP

#include "CorrespondenceFilter.hpp"
#include "InlierDetector.hpp"
#include "SymmetricCorrespondenceFilter.hpp"
#include "ViscoElasticTransformer.hpp"
#include "meshmonk/global.hpp"
#include <Eigen/Dense>
#include <math.h>
#include <memory.h>
#include <stdio.h>
#include <time.h>

typedef Eigen::Matrix<float, Eigen::Dynamic, registration::NUM_FEATURES>
    FeatureMat; // matrix Mx6 of type float
typedef Eigen::Matrix<int, Eigen::Dynamic, 3> FacesMat;

namespace registration {

class NonrigidRegistration {
  /*
  # GOAL
  This class performs icp-based nonrigid registration between two oriented
  pointclouds.

  # INPUTS
  -ioFloatingFeatures
  -inTargetFeatures
  -inFloatingFlags
  -inTargetFlags

  # OUTPUT
  Results are written in place to ioFloatingFeatures. Parameters: see
  set_parameters().
  */

public:
  void set_input(FeatureMat *const ioFloatingFeatures,
                 const FeatureMat *const inTargetFeatures,
                 const FacesMat *const inFloatingFaces,
                 const VecDynFloat *const inFloatingFlags,
                 const VecDynFloat *const inTargetFlags);
  void set_parameters(bool symmetric, size_t numNeighbours, float flagThreshold,
                      bool equalizePushPull, float kappaa,
                      bool inlierUseOrientation, size_t numIterations,
                      float sigmaSmoothing, size_t numViscousIterationsStart,
                      size_t numViscousIterationsEnd,
                      size_t numElasticIterationsStart,
                      size_t numElasticIterationsEnd,
                      float inlierSigmaMin = 0.1f,
                      float inlierSigmaMax = 10.0f);

  void update();

protected:
private:
  // # Inputs/Outputs
  FeatureMat *_ioFloatingFeatures = NULL;
  const FeatureMat *_inTargetFeatures = NULL;
  const FacesMat *_inFloatingFaces;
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
  float _sigmaSmoothing = 3.0;
  size_t _numViscousIterationsStart = 100;
  size_t _numViscousIterationsEnd = 1;
  size_t _numElasticIterationsStart = 100;
  size_t _numElasticIterationsEnd = 1;
  size_t _numViscousIterations = 100;
  size_t _numElasticIterations = 100;

  // # Internal Data structures

  // # Internal Parameters
  // ## Transformation
  float _viscousAnnealingRate = exp(
      log(float(_numViscousIterationsEnd) / float(_numViscousIterationsStart)) /
      _numIterations);
  float _elasticAnnealingRate = exp(
      log(float(_numElasticIterationsEnd) / float(_numElasticIterationsStart)) /
      _numIterations);

  // # Internal functions
};

} // namespace registration

#endif // NONRIGIDREGISTRATION_HPP
