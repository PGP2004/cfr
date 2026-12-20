#include "emd_k_means.h"

#include <algorithm>
#include <limits>
#include <numeric>
#include <random>
#include <span>
#include <stdexcept>
#include <vector>

namespace emd {
namespace {

// For one center: for every vertex v, the center's support sorted by distance from v.
// Computed once per center, then shared by every distance computation against it.
struct Cache {
    std::vector<float> sorted_distances; // [v * center_support + i]
    std::vector<size_t> nearest;         // [v * center_support + i] = index into the center's support
};

// Per-thread buffers for approx_emd.
struct Scratch {
    std::vector<float> targets;
    std::vector<float> remaining;
    std::vector<bool> done;
};

struct State {
    std::vector<Center> centers;
    std::vector<ClusterId> assignments;
    std::vector<ClusterId> prev_assignments;
    std::vector<size_t> counts;
    std::vector<float> min_dists;
    std::vector<Vertex> grouped; // multisets ordered by cluster
};

std::span<const Vertex> row(const Params& p, const std::vector<Vertex>& multisets, size_t i) {
    return {multisets.data() + i * p.multiset_size, p.multiset_size};
}

void fill_cache(const Params& p, const Center& ctr, Cache& cache) {
    const size_t k = p.center_support;
    cache.nearest.resize(p.num_verts * k);
    cache.sorted_distances.resize(p.num_verts * k);

    std::vector<size_t> order(k);
    std::vector<float> dist(k);
    for (size_t v = 0; v < p.num_verts; ++v) {
        for (size_t j = 0; j < k; ++j) dist[j] = p.weight_matrix[v * p.num_verts + ctr.verts[j]];
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return dist[a] < dist[b]; });
        for (size_t j = 0; j < k; ++j) {
            cache.nearest[v * k + j] = order[j];
            cache.sorted_distances[v * k + j] = dist[order[j]];
        }
    }
}

// Greedy approximation of the EMD between a multiset and a center: each point mass is moved
// to the nearest center vertices that still have capacity, in rounds of increasing distance.
float approx_emd(const Params& p, const Center& ctr, std::span<const Vertex> multiset, const Cache& cache, Scratch& s) {
    s.targets.assign(p.multiset_size, 1.0f / static_cast<float>(p.multiset_size));
    s.done.assign(p.multiset_size, false);
    s.remaining.assign(ctr.wts.begin(), ctr.wts.end());

    float cost = 0.0f;
    for (size_t i = 0; i < p.center_support; ++i) {
        for (size_t j = 0; j < p.multiset_size; ++j) {
            if (s.done[j]) continue;

            size_t idx = size_t{multiset[j]} * p.center_support + i;
            size_t c = cache.nearest[idx];
            float available = s.remaining[c];
            if (available == 0) continue;

            float d = cache.sorted_distances[idx];
            if (available < s.targets[j]) {
                cost += d * available;
                s.targets[j] -= available;
                s.remaining[c] = 0;
            } else {
                cost += d * s.targets[j];
                s.remaining[c] -= s.targets[j];
                s.targets[j] = 0;
                s.done[j] = true;
            }
        }
    }
    return cost;
}

// Turns vertex counts into a center: keeps the `center_support` heaviest vertices, normalized.
Center to_center(const Params& p, const std::vector<size_t>& counts) {
    std::vector<size_t> idx(counts.size());
    std::iota(idx.begin(), idx.end(), 0);
    std::nth_element(idx.begin(), idx.begin() + p.center_support, idx.end(),
                     [&](size_t a, size_t b) { return counts[a] > counts[b]; });

    Center ctr;
    ctr.verts.resize(p.center_support);
    ctr.wts.resize(p.center_support);
    float total = 0.0f;
    for (size_t i = 0; i < p.center_support; ++i) {
        ctr.verts[i] = static_cast<Vertex>(idx[i]);
        total += static_cast<float>(counts[idx[i]]);
    }
    for (size_t i = 0; i < p.center_support; ++i) ctr.wts[i] = static_cast<float>(counts[idx[i]]) / total;
    return ctr;
}

Center center_at(const Params& p, const std::vector<Vertex>& multisets, size_t i) {
    std::vector<size_t> counts(p.num_verts, 0);
    for (Vertex v : row(p, multisets, i)) ++counts[v];
    return to_center(p, counts);
}

// k-means++-style seeding, weighted by squared approximate EMD to the nearest chosen center.
void init_centers(Params& p, State& s, const std::vector<Vertex>& multisets, Cache& cache) {
    s.centers.resize(p.num_clusters);
    s.centers[0] = center_at(p, multisets, std::uniform_int_distribution<size_t>(0, p.num_multisets - 1)(p.rng));
    s.min_dists.assign(p.num_multisets, std::numeric_limits<float>::max()); // squared distances here

    for (size_t c = 1; c < p.num_clusters; ++c) {
        fill_cache(p, s.centers[c - 1], cache);
        float total = 0.0f;

        #pragma omp parallel
        {
            Scratch scratch;
            #pragma omp for reduction(+ : total) schedule(static)
            for (size_t i = 0; i < p.num_multisets; ++i) {
                float d = approx_emd(p, s.centers[c - 1], row(p, multisets, i), cache, scratch);
                s.min_dists[i] = std::min(s.min_dists[i], d * d);
                total += s.min_dists[i];
            }
        }

        float target = std::uniform_real_distribution<float>(0.0f, total)(p.rng);
        size_t chosen = 0;
        for (float cum = 0.0f; chosen + 1 < p.num_multisets; ++chosen) {
            cum += s.min_dists[chosen];
            if (cum >= target) break;
        }
        s.centers[c] = center_at(p, multisets, chosen);
    }
}

void assign(const Params& p, State& s, const std::vector<Vertex>& multisets, Cache& cache) {
    s.min_dists.assign(p.num_multisets, std::numeric_limits<float>::max());
    for (size_t c = 0; c < s.centers.size(); ++c) {
        fill_cache(p, s.centers[c], cache);

        #pragma omp parallel
        {
            Scratch scratch;
            #pragma omp for schedule(static)
            for (size_t i = 0; i < p.num_multisets; ++i) {
                float d = approx_emd(p, s.centers[c], row(p, multisets, i), cache, scratch);
                if (d < s.min_dists[i]) {
                    s.min_dists[i] = d;
                    s.assignments[i] = static_cast<ClusterId>(c);
                }
            }
        }
    }

    s.counts.assign(p.num_clusters, 0);
    for (ClusterId c : s.assignments) ++s.counts[c];
}

// Each center becomes its cluster's mean distribution, truncated to `center_support` vertices.
// Returns which clusters are empty.
std::vector<bool> update_centers(const Params& p, State& s, const std::vector<Vertex>& multisets) {
    std::vector<size_t> next(p.num_clusters, 0);
    for (size_t c = 1; c < p.num_clusters; ++c) next[c] = next[c - 1] + s.counts[c - 1] * p.multiset_size;

    s.grouped.resize(p.num_multisets * p.multiset_size);
    for (size_t i = 0; i < p.num_multisets; ++i) {
        std::span<const Vertex> m = row(p, multisets, i);
        std::copy(m.begin(), m.end(), s.grouped.begin() + next[s.assignments[i]]);
        next[s.assignments[i]] += p.multiset_size;
    }

    std::vector<bool> empty(p.num_clusters, false);
    std::vector<size_t> counts(p.num_verts);
    size_t start = 0;
    for (size_t c = 0; c < p.num_clusters; ++c) {
        if (s.counts[c] == 0) {
            empty[c] = true;
            continue;
        }
        size_t end = start + s.counts[c] * p.multiset_size;
        counts.assign(p.num_verts, 0);
        for (size_t i = start; i < end; ++i) ++counts[s.grouped[i]];
        start = end;
        s.centers[c] = to_center(p, counts);
    }
    return empty;
}

} // namespace

std::pair<std::vector<ClusterId>, std::vector<Center>> k_means(Params p, const std::vector<Vertex>& multisets) {
    if (multisets.size() != p.multiset_size * p.num_multisets) throw std::runtime_error("emd::k_means: multisets size doesn't match params");
    if (p.num_clusters > std::numeric_limits<ClusterId>::max()) throw std::runtime_error("emd::k_means: too many clusters");

    State s;
    Cache cache;
    // Sentinel: the first iteration swaps this into prev_assignments, where it can't match a real assignment.
    s.assignments.assign(p.num_multisets, std::numeric_limits<ClusterId>::max());
    init_centers(p, s, multisets, cache);

    std::uniform_int_distribution<size_t> any_multiset(0, p.num_multisets - 1);
    for (size_t iter = 0; iter < p.max_iters; ++iter) {
        s.prev_assignments.swap(s.assignments);
        s.assignments.assign(p.num_multisets, 0);

        assign(p, s, multisets, cache);
        std::vector<bool> empty = update_centers(p, s, multisets);
        for (size_t c = 0; c < p.num_clusters; ++c)
            if (empty[c]) s.centers[c] = center_at(p, multisets, any_multiset(p.rng));

        if (s.assignments == s.prev_assignments) break;
    }
    return {std::move(s.assignments), std::move(s.centers)};
}

} // namespace emd
