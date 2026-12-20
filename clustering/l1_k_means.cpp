#include "l1_k_means.h"

#include <algorithm>
#include <limits>
#include <random>
#include <span>
#include <vector>

namespace l1 {
namespace {

struct State {
    std::vector<Value> centers;          // num_clusters x dim
    std::vector<ClusterId> assignments;  // per point
    std::vector<ClusterId> prev_assignments;
    std::vector<size_t> counts;          // points per cluster
    std::vector<Value> grouped;          // per cluster, per dimension: that coordinate of its points
};

std::span<const Value> row(const std::vector<Value>& data, size_t i, size_t dim) {
    return {data.data() + i * dim, dim};
}

void copy_point(const ClusteringParams& p, const std::vector<Value>& pts, size_t pt, std::vector<Value>& centers, size_t c) {
    std::copy_n(pts.begin() + pt * p.dim, p.dim, centers.begin() + c * p.dim);
}

// k-means++ seeding: each new center is a point sampled with probability
// proportional to its squared distance to the nearest center chosen so far.
void init_centers(ClusteringParams& p, State& s, const std::vector<Value>& pts) {
    s.centers.assign(p.num_clusters * p.dim, 0);
    std::uniform_int_distribution<size_t> any_point(0, p.num_pts - 1);
    copy_point(p, pts, any_point(p.rng), s.centers, 0);

    std::vector<uint64_t> min_dist_sq(p.num_pts, std::numeric_limits<uint64_t>::max());
    for (size_t c = 1; c < p.num_clusters; ++c) {
        std::span<const Value> last = row(s.centers, c - 1, p.dim);
        uint64_t total = 0;

        #pragma omp parallel for reduction(+ : total) schedule(static)
        for (size_t i = 0; i < p.num_pts; ++i) {
            uint64_t d = static_cast<uint64_t>(distance(row(pts, i, p.dim), last));
            min_dist_sq[i] = std::min(min_dist_sq[i], d * d);
            total += min_dist_sq[i];
        }

        uint64_t target = std::uniform_int_distribution<uint64_t>(0, total)(p.rng);
        size_t chosen = 0;
        for (uint64_t cum = 0; chosen < p.num_pts; ++chosen) {
            cum += min_dist_sq[chosen];
            if (cum >= target) break;
        }
        copy_point(p, pts, std::min(chosen, p.num_pts - 1), s.centers, c);
    }
}

void assign(const ClusteringParams& p, State& s, const std::vector<Value>& pts) {
    #pragma omp parallel for schedule(static)
    for (size_t i = 0; i < p.num_pts; ++i) {
        int best = std::numeric_limits<int>::max();
        ClusterId best_c = 0;
        for (size_t c = 0; c < p.num_clusters; ++c) {
            int d = distance(row(pts, i, p.dim), row(s.centers, c, p.dim));
            if (d < best) { best = d; best_c = static_cast<ClusterId>(c); }
        }
        s.assignments[i] = best_c;
    }

    s.counts.assign(p.num_clusters, 0);
    for (ClusterId c : s.assignments) ++s.counts[c];
}

// Each center becomes the coordinate-wise median of its points. Returns which clusters are empty.
std::vector<bool> update_centers(const ClusteringParams& p, State& s, const std::vector<Value>& pts) {
    // Lay out each cluster's points one dimension at a time so every median is over a contiguous block.
    std::vector<size_t> next(p.num_clusters * p.dim);
    size_t offset = 0;
    for (size_t c = 0; c < p.num_clusters; ++c)
        for (size_t d = 0; d < p.dim; ++d) {
            next[c * p.dim + d] = offset;
            offset += s.counts[c];
        }

    s.grouped.resize(p.num_pts * p.dim);
    for (size_t i = 0; i < p.num_pts; ++i)
        for (size_t d = 0; d < p.dim; ++d)
            s.grouped[next[s.assignments[i] * p.dim + d]++] = pts[i * p.dim + d];

    std::vector<bool> empty(p.num_clusters, false);
    size_t start = 0;
    for (size_t c = 0; c < p.num_clusters; ++c) {
        if (s.counts[c] == 0) {
            empty[c] = true;
            continue;
        }
        for (size_t d = 0; d < p.dim; ++d) {
            auto block = s.grouped.begin() + start;
            std::nth_element(block, block + s.counts[c] / 2, block + s.counts[c]);
            s.centers[c * p.dim + d] = block[s.counts[c] / 2];
            start += s.counts[c];
        }
    }
    return empty;
}

} // namespace

std::pair<std::vector<ClusterId>, std::vector<Value>> k_means(ClusteringParams p, const std::vector<Value>& pts) {
    if (pts.size() != p.num_pts * p.dim) throw std::runtime_error("l1::k_means: pts size doesn't match params");
    if (p.num_clusters > std::numeric_limits<ClusterId>::max()) throw std::runtime_error("l1::k_means: too many clusters");

    State s;
    // Sentinel: the first iteration swaps this into prev_assignments, where it can't match a real assignment.
    s.assignments.assign(p.num_pts, std::numeric_limits<ClusterId>::max());
    init_centers(p, s, pts);

    std::uniform_int_distribution<size_t> any_point(0, p.num_pts - 1);
    for (size_t iter = 0; iter < p.max_iters; ++iter) {
        s.prev_assignments.swap(s.assignments);
        s.assignments.resize(p.num_pts);

        assign(p, s, pts);
        std::vector<bool> empty = update_centers(p, s, pts);
        for (size_t c = 0; c < p.num_clusters; ++c)
            if (empty[c]) copy_point(p, pts, any_point(p.rng), s.centers, c);

        if (s.assignments == s.prev_assignments) break;
    }
    return {std::move(s.assignments), std::move(s.centers)};
}

} // namespace l1
