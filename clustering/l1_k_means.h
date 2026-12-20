#pragma once
// k-means under the L1 distance: centers are coordinate-wise medians.
// Used for the river (1-D strengths) and the turn (strength histograms).

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace l1 {

using Value = uint8_t;      // a point coordinate: river strengths and turn histogram counts fit in a byte
using ClusterId = uint16_t;

inline int distance(std::span<const Value> a, std::span<const Value> b) {
    if (a.size() != b.size()) throw std::runtime_error("l1::distance: dimensions don't match");
    int sum = 0;
    for (size_t i = 0; i < a.size(); ++i) sum += std::abs(int(a[i]) - int(b[i]));
    return sum;
}

struct ClusteringParams {
    size_t num_clusters;
    size_t num_pts;
    size_t dim;
    size_t max_iters;
    std::mt19937 rng;
};

// Clusters `pts`: num_pts points of `dim` values each, stored row-major.
// Centers start with k-means++ seeding (weighted by squared distance); a cluster that
// ends up empty is reseeded at a random point. Stops when no assignment changes.
// Returns {assignment per point, centers (num_clusters x dim, row-major)}.
std::pair<std::vector<ClusterId>, std::vector<Value>> k_means(ClusteringParams params, const std::vector<Value>& pts);

} // namespace l1
