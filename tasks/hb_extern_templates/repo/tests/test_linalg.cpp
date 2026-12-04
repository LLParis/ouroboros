#include <cstddef>
#include <stdexcept>

#include "linalg/matrix.hpp"
#include "mini_test.hpp"

using linalg::Matrix;
using linalg::Vector;

TEST(int_matrix_shape_and_elements) {
    Matrix<int> m(2, 3);
    CHECK_EQ(m.rows(), std::size_t(2));
    CHECK_EQ(m.cols(), std::size_t(3));
    CHECK_EQ(m.at(1, 2), 0);
    m.at(1, 2) = 7;
    CHECK_EQ(m.at(1, 2), 7);
    bool threw = false;
    try {
        m.at(2, 0);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(square_int_product) {
    const Matrix<int> a(2, 2, {1, 2, 3, 4});
    const Matrix<int> b(2, 2, {5, 6, 7, 8});
    CHECK(a * b == (Matrix<int>(2, 2, {19, 22, 43, 50})));
}

TEST(float_matrix_times_vector) {
    const Matrix<float> m(2, 2, {1.0f, 2.0f, 3.0f, 4.0f});
    const Vector<float> v{1.0f, -1.0f};
    const Vector<float> out = m * v;
    CHECK_EQ(out.size(), std::size_t(2));
    CHECK_NEAR(out[0], -1.0, 1e-6);
    CHECK_NEAR(out[1], -1.0, 1e-6);
}

TEST(double_identity_and_trace) {
    const Matrix<double> id = Matrix<double>::identity(3);
    CHECK_NEAR(id.trace(), 3.0, 1e-12);
    CHECK_NEAR(id.at(0, 1), 0.0, 1e-12);
    const Matrix<double> m(2, 2, {1.5, 9.0, -4.0, 2.5});
    CHECK_NEAR(m.trace(), 4.0, 1e-12);
    CHECK(m * Matrix<double>::identity(2) == m);
}

TEST(transposed_square) {
    const Matrix<double> m(2, 2, {1.0, 2.0, 3.0, 4.0});
    CHECK(m.transposed() == (Matrix<double>(2, 2, {1.0, 3.0, 2.0, 4.0})));
}

TEST(int_cast_to_double) {
    const Matrix<int> m(1, 2, {3, -4});
    const Matrix<double> d = m.cast<double>();
    CHECK_NEAR(d.at(0, 0), 3.0, 1e-12);
    CHECK_NEAR(d.at(0, 1), -4.0, 1e-12);
}

TEST(int_vector_dot_and_sum) {
    const Vector<int> a{1, 2, 3};
    const Vector<int> b{4, 5, 6};
    CHECK_EQ(a.dot(b), 32);
    CHECK(a + b == (Vector<int>{5, 7, 9}));
    CHECK(Vector<int>(2) == (Vector<int>{0, 0}));
}

TEST(float_matrix_sum) {
    const Matrix<float> a(1, 2, {1.0f, 2.0f});
    const Matrix<float> b(1, 2, {0.5f, 0.25f});
    const Matrix<float> sum = a + b;
    CHECK_NEAR(sum.at(0, 1), 2.25, 1e-6);
    bool threw = false;
    try {
        a + Matrix<float>(2, 1);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(double_values_are_row_major) {
    const Matrix<double> m(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0});
    CHECK_NEAR(m.at(0, 2), 3.0, 1e-12);
    CHECK_NEAR(m.at(1, 0), 4.0, 1e-12);
    const Vector<double> out = m * Vector<double>{1.0, 0.0, 1.0};
    CHECK_NEAR(out[0], 4.0, 1e-12);
    CHECK_NEAR(out[1], 10.0, 1e-12);
}

TEST_MAIN
