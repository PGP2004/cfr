/**
 * @file L1_k_means.h
 * @brief L1 version of k-means clustering.
 * 
 * @note Low hanging fruit: Add some level of parallelization.
 */

#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <random>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

namespace L1{

using Value = uint8_t;      // a point coordinate (river strengths and turn CDF counts both fit in a byte)
using ClusterId = uint16_t; // which cluster a point belongs to

/// @brief L1 distance between two equal-length points.
/// @throws std::runtime_error if sizes differ.
inline int L1_dist(std::span<const Value> a, std::span<const Value> b){
    if (a.size() != b.size()) throw std::runtime_error("Dimensions dont match in L1 dist");
    int sum = 0;
    for (size_t i = 0; i < a.size(); ++i) sum += std::abs(int(a[i]) - int(b[i]));
    return sum;
}

/// @brief Contains a series of vectors reused throughout the clustering algorithm.
struct ClusterBuffer{
    std::vector<size_t> counts; //counts[i] = number of points assigned to cluster i.
    std::vector<Value> grouped; // Flattened array of points sorted by cluster, then by point index within each cluster

    std::vector<ClusterId> assignments; // assignments[i] = cluster to which i^th point belongs
    std::vector<ClusterId> prev_assignments; //Same layout as assignments but for prev iteration.

    std::vector<Value> centers; //Flattened array of centers
};

 /// @brief parameters that define behavior of the clustering algorithm
struct ClusteringParams{

    size_t num_clusters; //number of clusters the algorithm will form
    size_t num_pts; //number of points being clustered
    size_t dim; // dimension of points being clustered
    size_t max_iters; //maximum number of steps the algorihm can run for
    mutable std::mt19937 rng; 
};

/// @brief Randomly intializes centers for each cluster and writes this data into c_buff.centers
/// It selects intial centers via the following procedure. 
/// Throutout the description Let c_i = i^th center.
/// Select c_0 uniformly from the set of points
/// For i > 0: select c_i from a distribution W on the set of pts, where
///  W(p) is proportional to the square of the L1 distance between p and the closest existing center
void init_centers(const ClusteringParams& params, ClusterBuffer& c_buff, const std::vector<Value>& pts);

/// @brief Updates assignment and counts
/// Writes new assignments into the c_buff.assingments vector and new counts into c_buff.counts
void update_assignments_and_counts(const ClusteringParams& params, ClusterBuffer& c_buff, const std::vector<Value>& pts);

/// @brief  Writes the data from points into c_buff.grouped
/// sorted by cluster, then by point index within each cluster
void update_grouped(const ClusteringParams& params, ClusterBuffer& c_buff, const std::vector<Value>& pts);

/// @brief Given updated values for grouped, writes the new centers into c_buff.centers
/// The i^th center is given by the L1 centroid of the i^th cluster of points
/// @return re_init, where re_init[i] = True iff the i^th center needs to be re-initialized
/// @note Right now I re-initialize a center iff the cluster for that center is empty.
/// I should probably do something smarter, like I should have some param and if its sufficiently small I re-init
std::vector<bool> update_centers(const ClusteringParams& params, ClusterBuffer& c_buff);

/// @brief Writes the re-initialized centers into c_buff.centers, for which re_init[i] = True 
/// @warning Reseeds uniformly rather than with the heuristic used at initialization.
/// TODO: reseed with the same heuristic.
void reinit_centers(const ClusteringParams& params,ClusterBuffer& c_buff, const std::vector<Value>& pts, const std::vector<bool>& re_init); 
                    
/// @brief Runs one step of the clustering algorithm.
/// It computes the new cluster assignment and cluster sizes for the current centers. 
/// It updates c_buff.grouped with this information, 
/// It computes the new centers for each cluster and re-initializes any points that might need it
/// It checks if the algorithm has converged and updates the prev_assignments
/// @return changed, true iff at least one point was moved to a different cluster 
bool clustering_step(const ClusteringParams& params, ClusterBuffer& c_buff, const std::vector<Value>& pts);

/// @brief Runs L1 k-means on "pts" until convergence or max iterations.
/// @param params  number of clusters, dimension of vectors, number of points, and maximum number of iterations
/// @param pts: Flattened array of "params.num_pts" vectors of dimension "params.dim"
/// Given points [x_0, x_1, ...] with x_i[j] the j-th entry of the i-th vector:
///  pts = [x_0[0], ..., x_0[dim-1], x_1[0], ..., x_1[dim-1], ...]
/// @return {assignments, centroids}, assignments[i] is the cluster to which the i^th point is assigned
/// centroids : Flattened array of the "params.num_clusters" centroids of each cluster
///@throw Runtime error if pts.size() != params.num_pts*params.dim
std::pair<std::vector<ClusterId>, std::vector<Value>> l1_k_means(const ClusteringParams& params, const std::vector<Value>& pts);

}