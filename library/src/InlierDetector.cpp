#include "InlierDetector.hpp"
#include "meshmonk/logger.hpp"
#include "meshmonk/profiling.hpp"
#include <sstream>

namespace registration {

void InlierDetector::set_input(const FeatureMat *const inFeatures,
                               const FeatureMat *const inCorrespondingFeatures,
                               const VecDynFloat *const inCorrespondingFlags) {
  // # Set input
  _inFeatures = inFeatures;
  _inCorrespondingFeatures = inCorrespondingFeatures;
  _inCorrespondingFlags = inCorrespondingFlags;

  // # Update internal variables
  _numElements = _inFeatures->rows();
}

void InlierDetector::set_output(VecDynFloat *const ioProbability) {
  _ioProbability = ioProbability;
}

void InlierDetector::set_parameters(const float kappa,
                                    const bool useOrientation,
                                    const float minimalSigma,
                                    const float maximalSigma) {
  _kappa = kappa;
  _useOrientation = useOrientation;
  _minimalSigma = minimalSigma;
  _maximalSigma = maximalSigma;
}

void InlierDetector::update() {
#ifdef MESHMONK_PROFILING
  auto _t = g_profiler.scoped("InlierDetector::update");
#endif

  // # Flag based inlier/outlier classification
  // ## If a floating node is attracted to a corresponding node with flag 0.0,
  // ## its inlier weight should be made zero as well. So we can use the
  // ## corresponding flags as a first way to determine inlier weights for the
  // ## floating nodes.
  // ## -> Initialize the probabilities as a copy of the flags
  *_ioProbability = *_inCorrespondingFlags;

  // # Distance based inlier/outlier classification
  const float numDistanceBasedIterations = 10;
  for (size_t it = 0; it < numDistanceBasedIterations; it++) {
    // ## Re-calculate the parameters sigma and lambda
    float sigmaa = 0.0;
    float lambdaa = 0.0;
    float sigmaNumerator = 0.0;
    float sigmaDenominator = 0.0;
    for (size_t i = 0; i < _numElements; i++) {
      // ### Compute distance (squared)
      FeatureVec difVector =
          _inCorrespondingFeatures->row(i) - _inFeatures->row(i);
      const float distanceSquared = difVector.squaredNorm();

      sigmaNumerator += (*_ioProbability)[i] * distanceSquared;
      sigmaDenominator += (*_ioProbability)[i];
    }
    // ### sigma and lambda
    sigmaa = std::sqrt(sigmaNumerator / sigmaDenominator);
    // ### A point further than kappa * sigma is an outlier. When the RMS
    // ### distance lies beyond that cut-off even at the largest allowed sigma,
    // ### the clamp (not the data) rejects most points: usually a units issue.
    if (it == 0 && !_warnedSigmaClamp && sigmaa > _kappa * _maximalSigma) {
      _warnedSigmaClamp = true;
      std::ostringstream oss;
      oss << "typical correspondence distance (" << sigmaa
          << ") exceeds the inlier cut-off kappa * sigma_max ("
          << _kappa * _maximalSigma
          << ") in mesh units: most or all points will get inlier weight 0. "
             "The defaults suit millimetre-scale meshes that are roughly "
             "aligned. Rescale the meshes, align them first, or raise "
             "inlier_sigma_max.";
      meshmonk::log(meshmonk::LogLevel::Warning, oss.str());
    }
    if (sigmaa < _minimalSigma) {
      sigmaa = _minimalSigma;
    } else if (sigmaa > _maximalSigma) {
      sigmaa = _maximalSigma;
    }

    lambdaa = 1.0 / (std::sqrt(2.0 * 3.14159) * sigmaa) *
              std::exp(-0.5 * _kappa * _kappa);

    // ## Recalculate the distance-based probabilities
    for (size_t i = 0; i < _numElements; i++) {
      // ### Get squared distance
      FeatureVec difVector =
          _inCorrespondingFeatures->row(i) - _inFeatures->row(i);
      const float distanceSquared = difVector.squaredNorm();
      // ### Compute probability
      float probability =
          1.0 / (std::sqrt(2.0 * 3.14159) * sigmaa) *
          std::exp(-0.5 * distanceSquared / std::pow(sigmaa, 2.0));
      probability /= (probability + lambdaa);
      (*_ioProbability)[i] *= probability;
    }
  }

  // #Gradient Based inlier/outlier classification
  if (_useOrientation) {
    float averageOrientationInlierWeight =
        0.0f; // simply to warn the user when this is too low, they probably
              // have the normals flipped.
    for (size_t i = 0; i < _numElements; i++) {
      const Vec3Float normal = _inFeatures->row(i).tail(3);
      const Vec3Float correspondingNormal =
          _inCorrespondingFeatures->row(i).tail(3);
      // ## Dot product gives an idea of how well they point in the same
      // ## direction. This gives a weight between -1.0 and +1.0
      const float dotProduct = normal.dot(correspondingNormal);
      // ## Rescale this result so that it's continuous between 0.0 and +1.0
      float probability = dotProduct / 2.0 + 0.5;
      (*_ioProbability)[i] *= probability;
      averageOrientationInlierWeight += probability;
    }

    averageOrientationInlierWeight /= _numElements;
    if (averageOrientationInlierWeight < 0.5f) {
      meshmonk::log(
          meshmonk::LogLevel::Warning,
          "very low inlier weights due to surface normals. Are you sure one of "
          "the surfaces doesn't have its vertex normals flipped?");
    }
  }

} // end inlier_detection

} // namespace registration
