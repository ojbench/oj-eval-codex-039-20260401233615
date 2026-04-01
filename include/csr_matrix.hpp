// CSR Matrix implementation per assignment specification
#ifndef CSR_MATRIX_HPP
#define CSR_MATRIX_HPP

#include <vector>
#include <exception>

namespace sjtu {

class size_mismatch : public std::exception {
public:
    const char *what() const noexcept override { return "Size mismatch"; }
};

class invalid_index : public std::exception {
public:
    const char *what() const noexcept override { return "Index out of range"; }
};

template <typename T>
class CSRMatrix {
private:
    size_t n_rows{};
    size_t n_cols{};
    std::vector<size_t> indptr_;
    std::vector<size_t> indices_;
    std::vector<T> data_;

    static bool is_nonzero(const T &v) { return !(v == T{}); }

public:
    CSRMatrix &operator=(const CSRMatrix &other) = delete;
    CSRMatrix &operator=(CSRMatrix &&other) = delete;

    CSRMatrix(size_t n, size_t m) : n_rows(n), n_cols(m), indptr_(n + 1, 0) {}

    CSRMatrix(size_t n, size_t m, size_t count,
              const std::vector<size_t> &indptr,
              const std::vector<size_t> &indices,
              const std::vector<T> &data)
        : n_rows(n), n_cols(m), indptr_(indptr), indices_(indices), data_(data) {
        if (indptr_.size() != n_rows + 1) throw size_mismatch();
        if (indices_.size() != count || data_.size() != count) throw size_mismatch();
        if (!indptr_.empty() && indptr_.front() != 0) throw size_mismatch();
        if (!indptr_.empty() && indptr_.back() != count) throw size_mismatch();
        for (size_t i = 0; i + 1 < indptr_.size(); ++i) if (indptr_[i] > indptr_[i + 1]) throw size_mismatch();
        for (size_t k = 0; k < indices_.size(); ++k) if (indices_[k] >= n_cols) throw size_mismatch();
        // Ensure indices are strictly increasing within each row
        for (size_t i = 0; i < n_rows; ++i) {
            size_t s = indptr_[i], e = indptr_[i + 1];
            for (size_t k = s; k + 1 < e; ++k) if (!(indices_[k] < indices_[k + 1])) throw size_mismatch();
        }
    }

    CSRMatrix(size_t n, size_t m, const std::vector<std::vector<T>> &dense)
        : n_rows(n), n_cols(m), indptr_(n + 1, 0) {
        indices_.clear(); data_.clear();
        indices_.reserve(n > 0 ? n : 0);
        data_.reserve(indices_.capacity());
        for (size_t i = 0; i < n_rows; ++i) {
            if (i < dense.size()) {
                const auto &row = dense[i];
                if (row.size() < n_cols) {
                    // allow shorter rows; treat missing as zeros
                }
                for (size_t j = 0; j < n_cols && j < row.size(); ++j) {
                    const T &val = row[j];
                    if (is_nonzero(val)) {
                        indices_.push_back(j);
                        data_.push_back(val);
                    }
                }
            }
            indptr_[i + 1] = indices_.size();
        }
    }

    ~CSRMatrix() = default;

    size_t getRowSize() const { return n_rows; }
    size_t getColSize() const { return n_cols; }
    size_t getNonZeroCount() const { return data_.size(); }

    T get(size_t i, size_t j) const {
        if (i >= n_rows || j >= n_cols) throw invalid_index();
        size_t start = indptr_[i], end = indptr_[i + 1];
        size_t l = start, r = end;
        while (l < r) {
            size_t mid = (l + r) >> 1;
            if (indices_[mid] < j) l = mid + 1; else r = mid;
        }
        if (l < end && indices_[l] == j) return data_[l];
        return T{};
    }

    void set(size_t i, size_t j, const T &value) {
        if (i >= n_rows || j >= n_cols) throw invalid_index();
        size_t start = indptr_[i], end = indptr_[i + 1];
        // binary search for position
        size_t l = start, r = end;
        while (l < r) {
            size_t mid = (l + r) >> 1;
            if (indices_[mid] < j) l = mid + 1; else r = mid;
        }
        if (l < end && indices_[l] == j) {
            data_[l] = value; // update existing
            return;
        }
        // Skip inserting default-constructed zero values
        if (!is_nonzero(value)) return;
        size_t insert_pos = l;
        indices_.insert(indices_.begin() + insert_pos, j);
        data_.insert(data_.begin() + insert_pos, value);
        for (size_t r = i + 1; r < indptr_.size(); ++r) ++indptr_[r];
    }

    const std::vector<size_t> &getIndptr() const { return indptr_; }
    const std::vector<size_t> &getIndices() const { return indices_; }
    const std::vector<T> &getData() const { return data_; }

    std::vector<std::vector<T>> getMatrix() const {
        std::vector<std::vector<T>> dense(n_rows, std::vector<T>(n_cols, T{}));
        for (size_t i = 0; i < n_rows; ++i) {
            size_t start = indptr_[i], end = indptr_[i + 1];
            for (size_t k = start; k < end; ++k) {
                dense[i][indices_[k]] = data_[k];
            }
        }
        return dense;
    }

    std::vector<T> operator*(const std::vector<T> &vec) const {
        if (vec.size() != n_cols) throw size_mismatch();
        std::vector<T> res(n_rows, T{});
        for (size_t i = 0; i < n_rows; ++i) {
            T sum{};
            size_t start = indptr_[i], end = indptr_[i + 1];
            for (size_t k = start; k < end; ++k) {
                sum = sum + data_[k] * vec[indices_[k]];
            }
            res[i] = sum;
        }
        return res;
    }

    CSRMatrix getRowSlice(size_t l, size_t r) const {
        if (l > r || r > n_rows || l > n_rows) throw invalid_index();
        size_t new_n = r - l;
        std::vector<size_t> new_indptr(new_n + 1);
        std::vector<size_t> new_indices;
        std::vector<T> new_data;
        size_t start = indptr_[l];
        size_t total = indptr_[r] - start;
        new_indices.reserve(total);
        new_data.reserve(total);
        for (size_t i = l; i < r; ++i) {
            size_t row_start = indptr_[i];
            size_t row_end = indptr_[i + 1];
            for (size_t k = row_start; k < row_end; ++k) {
                new_indices.push_back(indices_[k]);
                new_data.push_back(data_[k]);
            }
            new_indptr[i - l + 1] = new_indices.size();
        }
        return CSRMatrix(new_n, n_cols, new_indices.size(), new_indptr, new_indices, new_data);
    }
};

} // namespace sjtu

#endif // CSR_MATRIX_HPP
