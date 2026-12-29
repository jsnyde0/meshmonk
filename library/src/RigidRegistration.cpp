#include "RigidRegistration.hpp"
#include "CorrespondenceFilterFactory.hpp"
#include "meshmonk/profiling.hpp"
#include <memory>

namespace registration {

void RigidRegistration::set_input(FeatureMat *const ioFloatingFeatures,
                                  const FeatureMat *const inTargetFeatures,
                                  const VecDynFloat *const inFloatingFlags,
                                  const VecDynFloat *const inTargetFlags) {
  _ioFloatingFeatures = ioFloatingFeatures;
  _inTargetFeatures = inTargetFeatures;
  _inFloatingFlags = inFloatingFlags;
  _inTargetFlags = inTargetFlags;
} // end set_input()

void RigidRegistration::set_parameters(bool symmetric, size_t numNeighbours,
                                       float flagThreshold,
                                       bool equalizePushPull, float kappaa,
                                       bool inlierUseOrientation,
                                       size_t numIterations, bool useScaling,
                                       float inlierSigmaMin,
                                       float inlierSigmaMax) {
  _symmetric = symmetric;
  _numNeighbours = numNeighbours;
  _flagThreshold = flagThreshold;
  _equalizePushPull = equalizePushPull;
  _kappaa = kappaa;
  _inlierSigmaMin = inlierSigmaMin;
  _inlierSigmaMax = inlierSigmaMax;
  _inlierUseOrientation = inlierUseOrientation;
  _numIterations = numIterations;
  _useScaling = useScaling;
} // end set_parameters()

void RigidRegistration::update() {
#ifdef MESHMONK_PROFILING
  auto _t = g_profiler.scoped("RigidRegistration::update");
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
  RigidTransformer rigidTransformer;
  rigidTransformer.set_input(&correspondingFeatures, &floatingWeights);
  rigidTransformer.set_output(_ioFloatingFeatures);
  rigidTransformer.set_parameters(_useScaling);

  // # Perform ICP
  for (size_t iteration = 0; iteration < _numIterations; iteration++) {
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
    rigidTransformer.update();

    // # Update final transformation matrix
    Mat4Float currentTransform = rigidTransformer.get_transformation();
    _transformationMatrix = currentTransform * _transformationMatrix;
  }

  // correspondenceFilter is automatically deleted by unique_ptr

} // end update()

} // namespace registration
