#include "SymmetricCorrespondenceFilter.hpp"
#include "meshmonk/profiling.hpp"

namespace registration {

void SymmetricCorrespondenceFilter::set_floating_input(
    const FeatureMat *const inFloatingFeatures,
    const VecDynFloat *const inFloatingFlags) {
  // # Set input
  _inFloatingFeatures = inFloatingFeatures;
  _inFloatingFlags = inFloatingFlags;

  // # Update internal parameters
  _numFloatingElements = _inFloatingFeatures->rows();

  // # Update the push and pull filters
  _pushFilter.set_floating_input(_inFloatingFeatures, _inFloatingFlags);
  // Pull source = floating mesh, which mutates between ICP iterations;
  // update() rebuilds its tree, so only rebind here.
  _pullFilter.rebind_target_input(_inFloatingFeatures, _inFloatingFlags);
}

void SymmetricCorrespondenceFilter::set_target_input(
    const FeatureMat *const inTargetFeatures,
    const VecDynFloat *const inTargetFlags) {
  // # Set input
  _inTargetFeatures = inTargetFeatures;
  _inTargetFlags = inTargetFlags;

  // # Update internal parameters
  _numTargetElements = _inTargetFeatures->rows();

  // # Update the push and pull filters
  // Push source = target mesh: static between set_target_input calls, so its
  // tree is built here once and not rebuilt in update() (bead mm-1f8).
  _pushFilter.set_target_input(_inTargetFeatures, _inTargetFlags);
  _pullFilter.set_floating_input(_inTargetFeatures, _inTargetFlags);
}

void SymmetricCorrespondenceFilter::set_parameters(
    const size_t numNeighbours, const float flagThreshold,
    const bool equalizePushPull) {
  _numNeighbours = numNeighbours;
  _flagThreshold = flagThreshold;
  _equalizePushPull = equalizePushPull;
  _pushFilter.set_parameters(_numNeighbours, _flagThreshold);
  _pullFilter.set_parameters(_numNeighbours, _flagThreshold);
  _pushFilter.set_affinity_normalization(false);
  _pullFilter.set_affinity_normalization(false);
}

void SymmetricCorrespondenceFilter::_update_push_and_pull() {

  // # Compute the push and pull affinity
  {
#ifdef MESHMONK_PROFILING
    auto _t_push = g_profiler.scoped("SymCorr::push_filter_update");
#endif
    _pushFilter.update();
  }
  {
#ifdef MESHMONK_PROFILING
    auto _t_pull = g_profiler.scoped("SymCorr::pull_filter_update");
#endif
    _pullFilter.update();
  }
  // # Get the affinities
  SparseMat pullAffinity;
  {
#ifdef MESHMONK_PROFILING
    auto _t_get = g_profiler.scoped("SymCorr::get_affinity_copies");
#endif
    _affinity = _pushFilter.get_affinity();
    pullAffinity = _pullFilter.get_affinity();
  }

  // # Normalize the affinities before fusing them?
  if (_equalizePushPull) {
#ifdef MESHMONK_PROFILING
    auto _t_norm = g_profiler.scoped("SymCorr::normalize_equalize");
#endif
    normalize_sparse_matrix(_affinity);
    normalize_sparse_matrix(pullAffinity);
  }

  // # Fuse the affinities
  {
#ifdef MESHMONK_PROFILING
    auto _t_fuse = g_profiler.scoped("SymCorr::fuse_affinities");
#endif
    fuse_affinities(_affinity,
                    pullAffinity); // helper to combine affinity matrices
  }

} // end _update_push_and_pull()

void SymmetricCorrespondenceFilter::update() {
#ifdef MESHMONK_PROFILING
  auto _t = g_profiler.scoped("SymmetricCorrespondenceFilter::update");
#endif
  // # Update the I/O for the push- and pull-filters
  _pushFilter.set_floating_input(_inFloatingFeatures, _inFloatingFlags);
  // Push tree (static target) was built in set_target_input(): rebind only.
  _pushFilter.rebind_target_input(_inTargetFeatures, _inTargetFlags);
  _pullFilter.set_floating_input(_inTargetFeatures, _inTargetFlags);
  // Pull source is the floating mesh, mutated in place every ICP iteration:
  // this is the one rebuild per iteration that must stay (bead mm-1f8).
  _pullFilter.rebind_target_input(_inFloatingFeatures, _inFloatingFlags);
  {
#ifdef MESHMONK_PROFILING
    auto _t_rb = g_profiler.scoped("SymCorr::pull_rebuild_kdtree");
#endif
    _pullFilter.rebuild_target_index();
  }

  // # Set the output for the pull filter so that we can extract the pull flags
  // later.
  FeatureMat pullFeatures = FeatureMat::Zero(_numTargetElements, NUM_FEATURES);
  VecDynFloat pullFlags = VecDynFloat::Ones(_numTargetElements);
  _pullFilter.set_output(&pullFeatures, &pullFlags);

  // # Update the push and pull filters.
  // ## This gives us the affinity matrices for both push and pull directions,
  // ## and the pull flags.
  _update_push_and_pull();

  // # The pull flags are updated. We now compute the corresponding pull flags.
  VecDynFloat correspondingPullFlags = VecDynFloat::Ones(_numFloatingElements);
  {
#ifdef MESHMONK_PROFILING
    auto _t_spmv = g_profiler.scoped("SymCorr::pull_flags_spmv");
#endif
    correspondingPullFlags = _affinity * pullFlags;
  }

  // # Use the affinity weights to determine corresponding features and flags.
  {
#ifdef MESHMONK_PROFILING
    auto _t_a2c = g_profiler.scoped("SymCorr::affinity_to_correspondences");
#endif
    BaseCorrespondenceFilter::_affinity_to_correspondences();
  }

  // # Merge the just computed corresponding flags with the corresponding pull
  // flags.
  (*BaseCorrespondenceFilter::_ioCorrespondingFlags) =
      (*BaseCorrespondenceFilter::_ioCorrespondingFlags)
          .cwiseProduct(correspondingPullFlags);

  // # Make these final flags binary again
  for (size_t i = 0; i < _numFloatingElements; i++) {
    if ((*BaseCorrespondenceFilter::_ioCorrespondingFlags)[i] >
        BaseCorrespondenceFilter::_flagThreshold) {
      (*BaseCorrespondenceFilter::_ioCorrespondingFlags)[i] = 1.0f;
    } else {
      (*BaseCorrespondenceFilter::_ioCorrespondingFlags)[i] = 0.0f;
    }
  }

} // end update()

} // namespace registration
