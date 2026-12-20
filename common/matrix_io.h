#pragma once
// The one binary file format: a MatrixHeader followed by num_rows * num_cols elements, row-major.
// Every data file the project writes (buckets, clustering intermediates, checkpoints) uses it.

#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// On-disk header. Its layout is the file format: don't reorder or resize fields.
struct MatrixHeader {
    uint64_t num_rows;
    uint64_t num_cols;
    uint64_t bytes_per_elt;
    bool is_signed;
    bool is_float;

    bool operator==(const MatrixHeader&) const = default;

    std::string type_string() const {
        return std::format("{}-byte {} {}", bytes_per_elt, is_signed ? "signed" : "unsigned", is_float ? "float" : "int");
    }
    std::string to_string() const {
        return std::format("{} x {} of {}", num_rows, num_cols, type_string());
    }
};

// The only way headers get made: everything but the shape comes from T.
template <typename T>
MatrixHeader make_header(uint64_t num_rows, uint64_t num_cols) {
    static_assert(std::is_arithmetic_v<T>, "matrices hold arithmetic types only");
    return MatrixHeader{
        .num_rows = num_rows,
        .num_cols = num_cols,
        .bytes_per_elt = sizeof(T),
        .is_signed = std::is_signed_v<T>,
        .is_float = std::is_floating_point_v<T>,
    };
}

// Reads a whole matrix, checking that the file holds T and is exactly the size its header says.
template <typename T>
std::pair<std::vector<T>, MatrixHeader> load_matrix_and_header(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot open " + path.string());

    MatrixHeader header;
    if (!in.read(reinterpret_cast<char*>(&header), sizeof(header)))
        throw std::runtime_error(path.string() + ": missing header");

    MatrixHeader want = make_header<T>(header.num_rows, header.num_cols);
    if (header != want)
        throw std::runtime_error(std::format("{} holds {}, but was read as {}", path.string(),
                                             header.type_string(), want.type_string()));

    const uint64_t expected = header.num_rows * header.num_cols * sizeof(T);
    const uint64_t on_disk = std::filesystem::file_size(path) - sizeof(header);
    if (on_disk != expected)
        throw std::runtime_error(std::format("{}: header says {} bytes of data, file has {}", path.string(), expected, on_disk));

    std::vector<T> data(header.num_rows * header.num_cols);
    if (!in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(expected)))
        throw std::runtime_error("read failed: " + path.string());
    return {std::move(data), header};
}

// Same, when only the data is needed.
template <typename T>
std::vector<T> load_matrix(const std::filesystem::path& path) {
    return load_matrix_and_header<T>(path).first;
}

// Streams a matrix to disk row by row, for outputs too big to hold in memory.
// Writes to "<path>.tmp" and only renames it to <path> in close(), after checking
// that exactly num_rows rows were written, so a file at <path> is always complete.
template <typename T>
class MatrixWriter {
public:
    MatrixWriter(const std::filesystem::path& path, uint64_t num_rows, uint64_t num_cols)
        : path(path), tmp(path.string() + ".tmp"),
          header(make_header<T>(num_rows, num_cols)), out(tmp, std::ios::binary) {
        if (!out) throw std::runtime_error("cannot open " + tmp.string());
        out.write(reinterpret_cast<const char*>(&header), sizeof(header));
    }

    void write_rows(const T* data, uint64_t n = 1) {
        out.write(reinterpret_cast<const char*>(data),
                   static_cast<std::streamsize>(n * header.num_cols * sizeof(T)));
        rows_written += n;
    }

    void close() {
        out.close();
        if (!out) throw std::runtime_error("write failed: " + path.string());
        if (rows_written != header.num_rows)
            throw std::runtime_error(std::format("{}: wrote {} rows, header says {}",
                                                 path.string(), rows_written, header.num_rows));
        std::filesystem::rename(tmp, path);
    }

private:
    std::filesystem::path path;
    std::filesystem::path tmp;
    MatrixHeader header;
    std::ofstream out;
    uint64_t rows_written = 0;
};

// Writes a whole row-major matrix in one go. num_rows is inferred from v.size() / num_cols.
template <typename T>
void write_matrix(const std::filesystem::path& path, const std::vector<T>& v, uint64_t num_cols = 1) {
    if (num_cols == 0 || v.size() % num_cols != 0)
        throw std::runtime_error(std::format("{}: {} elements do not fill rows of {}", path.string(), v.size(), num_cols));
    MatrixWriter<T> out(path, v.size() / num_cols, num_cols);
    out.write_rows(v.data(), v.size() / num_cols);
    out.close();
}
