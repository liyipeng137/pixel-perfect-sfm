#pragma once

#include <ceres/ceres.h>

#include "features/src/featurepatch.h"
#include "features/src/patch_interpolator.h"

#include "base/src/interpolation.h"

namespace pixsfm {

template <typename dtype, int CHANNELS, int N_NODES>
struct FeatureMetric2DCostFunctor {
  FeatureMetric2DCostFunctor(const FeaturePatch<dtype>& patch1,
                             const FeaturePatch<dtype>& patch2,
                             const InterpolationConfig& interpolation_config)
      : interpolation_config_(interpolation_config) {
    patch1_interpolator_.reset(
        new PatchInterpolator<dtype, CHANNELS>(interpolation_config_, patch1));
    patch2_interpolator_.reset(
        new PatchInterpolator<dtype, CHANNELS>(interpolation_config_, patch2));
  }

  static ceres::CostFunction* Create(
      const FeaturePatch<dtype>& patch1, const FeaturePatch<dtype>& patch2,
      const InterpolationConfig& interpolation_config) {
    return (new ceres::AutoDiffCostFunction<FeatureMetric2DCostFunctor,
                                            N_NODES * CHANNELS, 2, 2>(
        new FeatureMetric2DCostFunctor(patch1, patch2, interpolation_config)));
  }

  template <typename T>
  bool operator()(const T* const keypoint1, const T* const keypoint2,
                  T* residuals) const {
    T target_descriptor1[CHANNELS * N_NODES];
    T target_descriptor2[CHANNELS * N_NODES];

    if (N_NODES == 1) {
      patch1_interpolator_->Evaluate(keypoint1, target_descriptor1);
      patch2_interpolator_->Evaluate(keypoint2, target_descriptor2);
    } else {
      patch1_interpolator_->EvaluateNodes(keypoint1, target_descriptor1);
      patch2_interpolator_->EvaluateNodes(keypoint2, target_descriptor2);
    }

    for (int i = 0; i < CHANNELS * N_NODES; i++) {
      residuals[i] = target_descriptor1[i] - target_descriptor2[i];
    }

    return true;
  }

 protected:
  std::unique_ptr<PatchInterpolator<dtype, CHANNELS>> patch2_interpolator_;
  std::unique_ptr<PatchInterpolator<dtype, CHANNELS>> patch1_interpolator_;
  const InterpolationConfig& interpolation_config_;
};

}  // namespace pixsfm
