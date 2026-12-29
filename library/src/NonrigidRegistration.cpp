#include "NonrigidRegistration.hpp"
#include "CorrespondenceFilterFactory.hpp"
#include "meshmonk/profiling.hpp"
#include <memory>

namespace registration {

void NonrigidRegistration::set_input(FeatureMat *const ioFloatingFeatures,
                                     const FeatureMat *const inTargetFeatures,
                                     const FacesMat *const inFloatingFaces,
                                     const VecDynFloat *const inFloatingFlags,
                                     const VecDynFloat *const inTargetFlags) {
  _ioFloatingFeatures = ioFloatingFeatures;
  _inTargetFeatures = inTargetFeatures;
  _inFloatingFaces = inFloatingFaces;
  _inFloatingFlags = inFloatingFlags;
  _inTargetFlags = inTargetFlags;
} // end set_input()

void NonrigidRegistration::set_parameters(
    bool symmetric, size_t numNeighbours, float flagThreshold,
    bool equalizePushPull, float kappaa, bool inlierUseOrientation,
    size_t numIterations, float sigmaSmoothing,
    size_t numViscousIterationsStart, size_t numViscousIterationsEnd,
    size_t numElasticIterationsStart, size_t numElasticIterationsEnd,
    float inlierSigmaMin, float inlierSigmaMax) {
  _symmetric = symmetric;
  _numNeighbours = numNeighbours;
  _flagThreshold = flagThreshold;
  _equalizePushPull = equalizePushPull;
  _kappaa = kappaa;
  _inlierSigmaMin = inlierSigmaMin;
  _inlierSigmaMax = inlierSigmaMax;
  _inlierUseOrientation = inlierUseOrientation;
  _numIterations = numIterations;
  _sigmaSmoothing = sigmaSmoothing;
  _numViscousIterationsStart = numViscousIterationsStart;
  _numViscousIterationsEnd = numViscousIterationsEnd;
  _numElasticIterationsStart = numElasticIterationsStart;
  _numElasticIterationsEnd = numElasticIterationsEnd;
  _numViscousIterations = _numViscousIterationsStart;
  _numElasticIterations = _numElasticIterationsStart;

  if (_numViscousIterationsStart > 0) {
    _viscousAnnealingRate = exp(log(float(_numViscousIterationsEnd) /
                                    float(_numViscousIterationsStart)) /
                                (_numIterations - 1));
  } else {
    _viscousAnnealingRate = 1.0f;
  }
  if (_numElasticIterationsStart > 0) {
    _elasticAnnealingRate = exp(log(float(_numElasticIterationsEnd) /
                                    float(_numElasticIterationsStart)) /
                                (_numIterations - 1));
  } else {
    _elasticAnnealingRate = 1.0f;
  }
} // end set_parameters()

void NonrigidRegistration::update() {
#ifdef MESHMONK_PROFILING
  auto _t = g_profiler.scoped("NonrigidRegistration::update");
#endif

  // # Initializes
  size_t numFloatingVertices = _ioFloatingFeatures->rows();
  FeatureMat correspondingFeatures =
      FeatureMat::Zero(numFloatingVertices, registration::NUM_FEATURES);
  VecDynFloat correspondingFlags = VecDynFloat::Zero(numFloatingVertices);

  // # Set up the filters
  // ## Correspondence Filter
  auto correspondenceFilter = make_correspondence_filter(
      _symmetric, _numNeighbours, _flagThreshold, _equalizePushPull);
  correspondenceFilter->set_floating_input(_ioFloatingFeatures,
                                           _inFloatingFlags);
  correspondenceFilter->set_target_input(_inTargetFeatures, _inTargetFlags);
  correspondenceFilter->set_output(&correspondingFeatures, &correspondingFlags);

  // ## Inlier Filter
  VecDynFloat floatingWeights = VecDynFloat::Ones(numFloatingVertices);
  InlierDetector inlierDetector;
  inlierDetector.set_input(_ioFloatingFeatures, &correspondingFeatures,
                           &correspondingFlags);
  inlierDetector.set_output(&floatingWeights);
  inlierDetector.set_parameters(_kappaa, _inlierUseOrientation, _inlierSigmaMin,
                                _inlierSigmaMax);
  // ## Transformation Filter
  _numViscousIterations = _numViscousIterationsStart;
  _numElasticIterations = _numElasticIterationsStart;
  ViscoElasticTransformer transformer;
  transformer.set_input(&correspondingFeatures, &floatingWeights,
                        _inFloatingFlags, _inFloatingFaces);
  transformer.set_output(_ioFloatingFeatures);

  // # Perform ICP
  for (size_t iteration = 0; iteration < _numIterations; iteration++) {

    // # Anneal parameters
    _numViscousIterations =
        int(std::round(_numViscousIterationsStart *
                       std::pow(_viscousAnnealingRate, iteration)));
    if (_numViscousIterations < _numViscousIterationsEnd) {
      _numViscousIterations = _numViscousIterationsEnd;
    }
    _numElasticIterations =
        int(std::round(_numElasticIterationsStart *
                       std::pow(_elasticAnnealingRate, iteration)));
    if (_numElasticIterations < _numElasticIterationsEnd) {
      _numElasticIterations = _numElasticIterationsEnd;
    }

    // # Correspondences
    // Target is static across iterations: its kd-tree was built by the
    // set_target_input() above the loop (bead mm-1f8); only the floating
    // mesh is re-bound here.
    correspondenceFilter->set_floating_input(_ioFloatingFeatures,
                                             _inFloatingFlags);
    correspondenceFilter->update();

    // # Inlier Detection
    inlierDetector.update();

    // # Transformation
    transformer.set_parameters(10, _sigmaSmoothing, _numViscousIterations,
                               _numElasticIterations);
    transformer.update();
  }

  // correspondenceFilter is automatically deleted by unique_ptr

} // end update()

} // namespace registration
