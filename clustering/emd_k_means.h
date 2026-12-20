#pragma once
// k-means under an approximate Earth Mover's Distance, for distributions over the vertices
// of a weighted graph. Implements Algorithm 2 of Ganzfried & Sandholm, "Potential-Aware
// Imperfect-Recall Abstraction with Earth Mover's Distance in Imperfect-Information Games"
// (AAAI 2014): https://www.cs.cmu.edu/~sandholm/potential-aware_imperfect-recall.aaai14.pdf
//
// Points and centers are stored differently:
//   point  - a multiset: `multiset_size` vertex draws; vertex v has mass (#times v appears) / multiset_size
//   center - sparse: mass wts[i] on vertex verts[i], zero elsewhere (at most `center_support` vertices)
// Here the vertices are turn buckets and each point is a flop hand's distribution over them.

#include <cstddef>
#include <cstdint>
#include <random>
#include <utility>
#include <vector>

namespace emd {

using Vertex = uint16_t;
using ClusterId = uint16_t;

struct Center {
    std::vector<float> wts;
    std::vector<Vertex> verts;
};

struct Params {
    size_t num_clusters;
    size_t num_verts;
    size_t center_support;            // centers keep only their this-many heaviest vertices
    size_t multiset_size;
    size_t num_multisets;
    std::vector<float> weight_matrix; // num_verts x num_verts, symmetric: distance between vertices
    size_t max_iters;
    std::mt19937 rng;
};

// Clusters `multisets` (num_multisets x multiset_size, row-major). Centers start with
// k-means++-style seeding (weighted by squared distance); each step's new center is the
// cluster's mean distribution truncated to `center_support` vertices (an approximation of
// the EMD centroid). Empty clusters are reseeded at a random point. Stops when no assignment changes.
// Returns {assignment per multiset, centers}.
std::pair<std::vector<ClusterId>, std::vector<Center>> k_means(Params params, const std::vector<Vertex>& multisets);

} // namespace emd
