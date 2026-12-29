#ifndef MESHMONK_PARAMS_HPP
#define MESHMONK_PARAMS_HPP

// All param structs use MATLAB demo values as defaults (NOT legacy C++
// defaults). Field order is STABLE across minor versions (v0.x -> v0.x+1);
// reordering requires an ADR update. C++ callers use C++20 designated
// initializers; nanobind shim uses named nb::arg() bindings.

namespace meshmonk {

struct CorrespondenceParams {
  bool symmetric = true;
  int num_neighbours = 3;      // MATLAB: 3, NOT legacy C++ default of 5
  float flag_threshold = 0.9f; // MATLAB: 0.9, NOT legacy C++ default of 0.99
  bool equalize_push_pull = false;
};

struct InlierParams {
  float kappa = 12.0f; // MATLAB: 12.0, NOT legacy C++ default of 4.0
  bool use_orientation = true;
  // Bounds on the inlier detector's distance scale (sigma), in mesh units. The
  // defaults suit faces in millimetres; other units need other bounds.
  // Precondition: finite, 0 < sigma_min <= sigma_max. The Python bindings
  // check it; C++ callers must ensure it.
  float sigma_min = 0.1f;
  float sigma_max = 10.0f;
};

struct ViscoElasticParams {
  float sigma = 3.0f;
  int num_viscous_iterations_start =
      200; // fallback for nonrigid; pyramid auto-sets to num_iterations at
           // Python level
  int num_viscous_iterations_end = 1;
  int num_elastic_iterations_start = 200;
  int num_elastic_iterations_end = 1;
};

struct DownsampleSchedule {
  float float_start = 50.f;
  float target_start = 70.f;
  float float_end = 0.f;
  float target_end = 0.f;
};

struct RigidParams {
  CorrespondenceParams correspondences;
  InlierParams inliers;
  int num_iterations = 80; // MATLAB: 80, NOT legacy C++ default of 20
  bool use_scaling = false;
};

struct NonrigidParams {
  CorrespondenceParams correspondences;
  InlierParams inliers;
  ViscoElasticParams transform;
  int num_iterations = 200; // MATLAB: 200, NOT legacy C++ default of 60
};

struct PyramidParams {
  CorrespondenceParams correspondences;
  InlierParams inliers;
  ViscoElasticParams transform;
  DownsampleSchedule downsample;
  int num_iterations = 90; // MATLAB: 90, NOT legacy C++ default of 60
  int num_pyramid_layers = 3;
  // Note: correspondences.flag_threshold is overridden to 0.999f at the Python
  // binding level (pyramid_register) to match the MATLAB pyramid default.
  // PyramidParams is kept aggregate (no user-defined constructor) per ADR D6.
};

} // namespace meshmonk

#endif // MESHMONK_PARAMS_HPP
