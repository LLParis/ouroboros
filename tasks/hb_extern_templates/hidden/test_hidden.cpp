#include <cstddef>
#include <stdexcept>

#include "client_frac.hpp"
#include "linalg/matrix.hpp"
#include "mini_test.hpp"

using linalg::Matrix;
using linalg::Vector;

template <typename Fn>
static bool throws_invalid(Fn fn) {
    try {
        fn();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

TEST(product_of_non_square_matrices) {
    const Matrix<int> a(2, 3, {1, 0, 2, -1, 3, 1});
    const Matrix<int> b(3, 4, {3, 1, 0, 2, 2, 1, 1, 0, 1, 0, 4, 1});
    const Matrix<int> p = a * b;
    CHECK_EQ(p.rows(), std::size_t(2));
    CHECK_EQ(p.cols(), std::size_t(4));
    CHECK(p == (Matrix<int>(2, 4, {5, 1, 8, 4, 4, 2, 7, -1})));
    const Matrix<double> row(1, 3, {1.0, 2.0, 3.0});
    const Matrix<double> col(3, 1, {4.0, 5.0, 6.0});
    CHECK_NEAR((row * col).at(0, 0), 32.0, 1e-12);
    CHECK_EQ((col * row).rows(), std::size_t(3));
    CHECK_NEAR((col * row).at(2, 1), 12.0, 1e-12);
}

TEST(product_of_misfit_shapes_throws) {
    const Matrix<int> a(2, 2, {1, 2, 3, 4});
    const Matrix<int> b(3, 2);
    CHECK(throws_invalid([&] { (void)(a * b); }));
    const Matrix<float> c(2, 3);
    CHECK(throws_invalid([&] { (void)(c * c); }));
    CHECK(throws_invalid([&] { (void)(Matrix<double>(4, 1) * Matrix<double>(4, 1)); }));
}

TEST(equal_matrices_have_the_same_shape) {
    const Matrix<int> wide(2, 3, {1, 2, 3, 4, 5, 6});
    const Matrix<int> tall(3, 2, {1, 2, 3, 4, 5, 6});
    CHECK(!(wide == tall));
    CHECK(!(Matrix<double>(1, 4) == Matrix<double>(2, 2)));
    CHECK(!(Matrix<float>(0, 3) == Matrix<float>(3, 0)));
    CHECK(wide == (Matrix<int>(2, 3, {1, 2, 3, 4, 5, 6})));
}

TEST(the_number_of_values_must_fit_the_shape) {
    CHECK(throws_invalid([] { Matrix<int>(2, 2, {1, 2, 3}); }));
    CHECK(throws_invalid([] { Matrix<double>(1, 2, {1.0, 2.0, 3.0}); }));
    CHECK(throws_invalid([] { Matrix<float>(0, 0, {1.0f}); }));
    CHECK_EQ(Matrix<int>(1, 1, {9}).at(0, 0), 9);
}

TEST(vectors_of_different_sizes_do_not_mix) {
    const Vector<int> a{1, 2, 3};
    const Vector<int> b{4, 5};
    CHECK(throws_invalid([&] { (void)a.dot(b); }));
    CHECK(throws_invalid([&] { (void)(a + b); }));
    CHECK(throws_invalid([&] { (void)(Matrix<double>(2, 3) * Vector<double>{1.0, 2.0}); }));
    CHECK_NEAR((Vector<float>{0.5f, 2.0f}.dot(Vector<float>{4.0f, 0.25f})), 2.5, 1e-6);
}

TEST(transposed_changes_the_shape) {
    const Matrix<int> m(2, 3, {1, 2, 3, 4, 5, 6});
    const Matrix<int> t = m.transposed();
    CHECK_EQ(t.rows(), std::size_t(3));
    CHECK_EQ(t.cols(), std::size_t(2));
    CHECK(t == (Matrix<int>(3, 2, {1, 4, 2, 5, 3, 6})));
    CHECK(t.transposed() == m);
    CHECK_EQ(Matrix<float>(1, 5).transposed().rows(), std::size_t(5));
}

TEST(trace_needs_a_square_matrix) {
    CHECK(throws_invalid([] { (void)Matrix<int>(2, 3).trace(); }));
    CHECK(throws_invalid([] { (void)Matrix<double>(3, 1).trace(); }));
    CHECK_EQ((Matrix<int>(3, 3, {1, 9, 9, 9, 2, 9, 9, 9, 3}).trace()), 6);
    CHECK_EQ(Matrix<int>().trace(), 0);
}

TEST(every_cast_between_the_provided_types) {
    const Matrix<double> d(1, 3, {2.75, -2.75, 7.0});
    const Matrix<int> i = d.cast<int>();
    CHECK(i == (Matrix<int>(1, 3, {2, -2, 7})));
    const Matrix<float> f = d.cast<float>();
    CHECK_NEAR(f.at(0, 0), 2.75, 1e-6);
    CHECK(d.cast<double>() == d);
    CHECK(i.cast<int>() == i);
    CHECK_NEAR(i.cast<float>().at(0, 1), -2.0, 1e-6);
    CHECK_NEAR(i.cast<double>().at(0, 2), 7.0, 1e-12);
    CHECK(f.cast<int>() == i);
    CHECK_NEAR(f.cast<double>().at(0, 1), -2.75, 1e-6);
    CHECK(f.cast<float>() == f);
    CHECK_EQ(Matrix<float>(2, 3).cast<int>().cols(), std::size_t(3));
}

TEST(identity_of_every_provided_type) {
    CHECK(Matrix<int>::identity(2) == (Matrix<int>(2, 2, {1, 0, 0, 1})));
    CHECK(Matrix<float>::identity(1) == (Matrix<float>(1, 1, {1.0f})));
    const Matrix<double> m(2, 3, {1.0, 2.0, 3.0, 4.0, 5.0, 6.0});
    CHECK(Matrix<double>::identity(2) * m == m);
    CHECK(m * Matrix<double>::identity(3) == m);
}

TEST(a_client_type_multiplies) {
    const Matrix<Frac> a(2, 2, {Frac(1, 2), Frac(1, 3), Frac(0), Frac(2)});
    const Matrix<Frac> b(2, 1, {Frac(2), Frac(3, 4)});
    const Matrix<Frac> p = a * b;
    CHECK_EQ(p.rows(), std::size_t(2));
    CHECK_EQ(p.cols(), std::size_t(1));
    CHECK(p.at(0, 0) == Frac(5, 4));
    CHECK(p.at(1, 0) == Frac(3, 2));
    CHECK(throws_invalid([&] { (void)(b * b); }));
}

TEST(a_client_type_transposes_and_traces) {
    const Matrix<Frac> m(2, 3, {Frac(1), Frac(2), Frac(3), Frac(1, 2), Frac(1, 3), Frac(1, 6)});
    const Matrix<Frac> t = m.transposed();
    CHECK_EQ(t.rows(), std::size_t(3));
    CHECK(t.at(2, 1) == Frac(1, 6));
    const Matrix<Frac> sq(2, 2, {Frac(1, 2), Frac(7), Frac(7), Frac(1, 3)});
    CHECK(sq.trace() == Frac(5, 6));
    CHECK(throws_invalid([&] { (void)m.trace(); }));
}

TEST(a_client_type_with_vectors) {
    const Vector<Frac> v{Frac(1, 2), Frac(1, 4)};
    const Vector<Frac> w{Frac(2), Frac(4)};
    CHECK(v.dot(w) == Frac(2));
    CHECK(v + w == (Vector<Frac>{Frac(5, 2), Frac(17, 4)}));
    const Matrix<Frac> m(1, 2, {Frac(1, 3), Frac(2, 3)});
    const Vector<Frac> out = m * v;
    CHECK_EQ(out.size(), std::size_t(1));
    CHECK(out[0] == Frac(1, 3));
    CHECK(throws_invalid([&] { (void)v.dot(Vector<Frac>{Frac(1)}); }));
}

TEST(a_client_type_identity_and_shapes) {
    const Matrix<Frac> id = Matrix<Frac>::identity(3);
    CHECK(id.trace() == Frac(3));
    CHECK(id.at(0, 2) == Frac());
    const Matrix<Frac> m(3, 1, {Frac(1, 7), Frac(2, 7), Frac(3, 7)});
    CHECK(id * m == m);
    CHECK(!(m == m.transposed()));
    CHECK(throws_invalid([] { Matrix<Frac>(2, 2, {Frac(1)}); }));
    CHECK(Matrix<Frac>(3, 3) + id == id.transposed());
}

TEST(sums_of_a_client_type) {
    const Matrix<Frac> a(1, 2, {Frac(1, 2), Frac(1, 3)});
    const Matrix<Frac> b(1, 2, {Frac(1, 2), Frac(2, 3)});
    CHECK(a + b == (Matrix<Frac>(1, 2, {Frac(1), Frac(1)})));
    CHECK(throws_invalid([&] { (void)(a + a.transposed()); }));
    CHECK(!(a == b));
}

TEST_MAIN
