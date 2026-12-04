#include <cstdint>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "cell.hpp"
#include "counted.hpp"
#include "mini_test.hpp"

using Kind = Cell::Kind;

static const std::string kLong = "a text value that is far too long for the small string buffer";

template <typename E, typename F>
static bool throws(F&& call) {
    try {
        call();
    } catch (const E&) {
        return true;
    }
    return false;
}

static bool aligned_mat(const Cell& c) {
    return reinterpret_cast<std::uintptr_t>(&c.as_mat()) % alignof(Mat) == 0;
}

static Mat mat(double base) { return Mat{{base, base + 1, base + 2, base + 3}}; }

struct Holder {
    char tag;
    Cell cell;
};

TEST(mat_values_are_aligned_everywhere) {
    Cell local(mat(1));
    CHECK(aligned_mat(local));
    std::vector<Cell> many;
    for (int i = 0; i < 9; ++i) many.emplace_back(mat(i));
    for (int i = 0; i < 9; ++i) {
        CHECK(aligned_mat(many[i]));
        CHECK(many[i].as_mat() == mat(i));
    }
    Cell arr[5];
    for (int i = 0; i < 5; ++i) {
        arr[i].emplace_mat(mat(10 * i));
        CHECK(aligned_mat(arr[i]));
    }
    std::unique_ptr<Holder> h(new Holder{'x', Cell(mat(7))});
    CHECK(aligned_mat(h->cell));
    auto heap = std::make_unique<Cell[]>(3);
    for (int i = 0; i < 3; ++i) {
        heap[i] = Cell(mat(i));
        CHECK(aligned_mat(heap[i]));
    }
    many.erase(many.begin());
    for (int i = 0; i < 8; ++i) {
        CHECK(aligned_mat(many[i]));
        CHECK(many[i].as_mat() == mat(i + 1));
    }
}

TEST(emplace_may_use_the_current_value) {
    {
        Cell t(kLong);
        t.emplace_text(t.as_text());
        CHECK_EQ(t.as_text(), kLong);
        std::string& r = t.emplace_text(t.as_text() + "+");
        CHECK_EQ(r, kLong + "+");
        Cell b(Counted(9));
        b.emplace_blob(b.as_blob());
        CHECK_EQ(b.as_blob().value, 9);
        CHECK_EQ(b.as_blob().note, Counted(9).note);
        CHECK_EQ(Counted::live, 1);
        Cell m(mat(2));
        m.emplace_mat(m.as_mat());
        CHECK(m.as_mat() == mat(2));
        Cell i(std::int64_t(4));
        i.emplace_int(i.as_int() * 2);
        CHECK_EQ(i.as_int(), std::int64_t(8));
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(a_failed_emplace_keeps_the_old_value) {
    {
        Counted source(5);
        Cell t(kLong);
        Counted::fuse = 1;
        CHECK(throws<std::runtime_error>([&] { t.emplace_blob(source); }));
        CHECK(t.kind() == Kind::Text);
        CHECK_EQ(t.as_text(), kLong);
        Cell b(Counted(1));
        Counted::fuse = 1;
        CHECK(throws<std::runtime_error>([&] { b.emplace_blob(source); }));
        CHECK(b.kind() == Kind::Blob);
        CHECK_EQ(b.as_blob().value, 1);
        CHECK_EQ(Counted::live, 2);
        Counted::fuse = 0;
        b.emplace_blob(source);
        CHECK_EQ(b.as_blob().value, 5);
        CHECK_EQ(Counted::live, 2);
    }
    Counted::fuse = 0;
    CHECK_EQ(Counted::live, 0);
}

TEST(a_failed_copy_assignment_leaves_the_cell_valueless) {
    {
        Cell blob(Counted(3));
        Cell target(kLong);
        Counted::fuse = 1;
        CHECK(throws<std::runtime_error>([&] { target = blob; }));
        Counted::fuse = 0;
        CHECK(target.kind() == Kind::Valueless);
        CHECK(target.valueless());
        CHECK(throws<std::logic_error>([&] { target.as_text(); }));
        CHECK(throws<std::logic_error>([&] { target.as_blob(); }));
        CHECK_EQ(Counted::live, 1);
        target = blob;
        CHECK_EQ(target.as_blob().value, 3);
        CHECK_EQ(Counted::live, 2);
        Cell other(kLong);
        Counted::fuse = 1;
        CHECK(throws<std::runtime_error>([&] { other = blob; }));
        Counted::fuse = 0;
        CHECK(other.valueless());
    }
    Counted::fuse = 0;
    CHECK_EQ(Counted::live, 0);
}

static Cell make_valueless() {
    Cell blob(Counted(1));
    Cell c(kLong);
    Counted::fuse = 1;
    try {
        c = blob;
    } catch (const std::runtime_error&) {
    }
    Counted::fuse = 0;
    return c;
}

TEST(valueless_cells_behave_like_cells) {
    {
        Cell v = make_valueless();
        CHECK(v.valueless());
        Cell copy(v);
        CHECK(copy.valueless());
        CHECK(copy == v);
        CHECK(!(copy == Cell()));
        Cell moved(std::move(copy));
        CHECK(moved.valueless());
        CHECK(copy.kind() == Kind::Empty);
        Cell t(kLong);
        t = v;
        CHECK(t.valueless());
        t.swap(moved);
        CHECK(t.valueless() && moved.valueless());
        Cell n(std::int64_t(2));
        n.swap(t);
        CHECK(n.valueless());
        CHECK_EQ(t.as_int(), std::int64_t(2));
        n.emplace_text(kLong);
        CHECK_EQ(n.as_text(), kLong);
        moved.reset();
        CHECK(moved.kind() == Kind::Empty);
        v = Cell(Counted(4));
        CHECK_EQ(v.as_blob().value, 4);
        CHECK_EQ(Counted::live, 1);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(a_moved_from_cell_is_empty) {
    {
        Cell b(Counted(2));
        Cell to(std::move(b));
        CHECK(b.kind() == Kind::Empty);
        CHECK_EQ(Counted::live, 1);
        Cell t(kLong);
        Cell other(Counted(8));
        other = std::move(t);
        CHECK(t.kind() == Kind::Empty);
        CHECK_EQ(other.as_text(), kLong);
        CHECK_EQ(Counted::live, 1);
        t = std::move(to);
        CHECK(to.kind() == Kind::Empty);
        CHECK_EQ(t.as_blob().value, 2);
        CHECK_EQ(Counted::live, 1);
        Cell e;
        Cell e2(std::move(e));
        CHECK(e.kind() == Kind::Empty && e2.kind() == Kind::Empty);
        b = Cell(mat(1));
        CHECK(b.as_mat() == mat(1));
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(self_assignment_changes_nothing) {
    {
        Cell t(kLong);
        Cell b(Counted(6));
        Cell i(std::int64_t(5));
        Cell m(mat(3));
        Cell* cells[] = {&t, &b, &i, &m};
        for (Cell* c : cells) {
            Cell& self = *c;
            Cell before(*c);
            *c = self;
            CHECK(*c == before);
            *c = std::move(self);
            CHECK(*c == before);
            c->swap(self);
            CHECK(*c == before);
        }
        CHECK_EQ(t.as_text(), kLong);
        CHECK_EQ(b.as_blob().note, Counted(6).note);
        CHECK_EQ(Counted::live, 1);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(swap_handles_every_pair_of_kinds) {
    {
        auto make = [](int k) {
            switch (k) {
            case 0: return Cell();
            case 1: return Cell(std::int64_t(11));
            case 2: return Cell(kLong);
            case 3: return Cell(Counted(13));
            default: return Cell(mat(14));
            }
        };
        for (int x = 0; x < 5; ++x) {
            for (int y = 0; y < 5; ++y) {
                Cell a = make(x), b = make(y);
                const Cell a0(a), b0(b);
                a.swap(b);
                CHECK(a == b0);
                CHECK(b == a0);
                b.swap(a);
                CHECK(a == a0 && b == b0);
            }
        }
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(copies_of_every_kind_are_independent) {
    {
        Cell b(Counted(21));
        Cell bc(b);
        bc.as_blob().value = 22;
        CHECK_EQ(b.as_blob().value, 21);
        CHECK_EQ(Counted::live, 2);
        Cell m(mat(1));
        Cell mc(m);
        mc.as_mat().v[0] = 100;
        CHECK(m.as_mat() == mat(1));
        CHECK(aligned_mat(mc));
        Cell i(std::int64_t(1));
        Cell ic(i);
        ic.as_int() = 2;
        CHECK_EQ(i.as_int(), std::int64_t(1));
        Cell e;
        Cell ec(e);
        CHECK(ec.kind() == Kind::Empty);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(same_kind_assignment_reuses_the_value) {
    {
        Cell a(Counted(1));
        Cell b(Counted(2));
        Counted* where = &a.as_blob();
        a = b;
        CHECK(&a.as_blob() == where);
        CHECK_EQ(a.as_blob().value, 2);
        CHECK_EQ(Counted::live, 2);
        Counted::fuse = 1;
        a = b;
        Counted::fuse = 0;
        CHECK_EQ(a.as_blob().value, 2);
        Cell t(kLong), u(std::string("x"));
        t = u;
        CHECK_EQ(t.as_text(), std::string("x"));
    }
    Counted::fuse = 0;
    CHECK_EQ(Counted::live, 0);
}

TEST(cells_in_a_growing_vector) {
    {
        std::vector<Cell> v;
        for (int i = 0; i < 40; ++i) {
            switch (i % 4) {
            case 0: v.emplace_back(std::int64_t(i)); break;
            case 1: v.emplace_back(kLong + std::to_string(i)); break;
            case 2: v.emplace_back(Counted(i)); break;
            default: v.emplace_back(mat(i)); break;
            }
        }
        CHECK_EQ(Counted::live, 10);
        v.erase(v.begin() + 3, v.begin() + 11);
        CHECK_EQ(Counted::live, 8);
        std::vector<Cell> copy = v;
        CHECK_EQ(Counted::live, 16);
        for (std::size_t i = 0; i < v.size(); ++i) {
            CHECK(copy[i] == v[i]);
            if (v[i].kind() == Kind::Mat) CHECK(aligned_mat(v[i]) && aligned_mat(copy[i]));
        }
        CHECK(v[3].as_mat() == mat(11));
        CHECK_EQ(v[4].as_int(), std::int64_t(12));
        CHECK_EQ(v[5].as_text(), kLong + "13");
        copy.clear();
        CHECK_EQ(Counted::live, 8);
    }
    CHECK_EQ(Counted::live, 0);
}

TEST(every_held_object_is_destroyed_once) {
    {
        Cell c(Counted(1));
        c.emplace_int(2);
        CHECK_EQ(Counted::live, 0);
        c.emplace_blob(Counted(3));
        c = Cell(kLong);
        CHECK_EQ(Counted::live, 0);
        c = Cell(Counted(4));
        CHECK_EQ(Counted::live, 1);
        Cell other(std::int64_t(1));
        c = other;
        CHECK_EQ(Counted::live, 0);
        c.emplace_blob(Counted(5));
        c.emplace_mat(mat(1));
        CHECK_EQ(Counted::live, 0);
        c.emplace_blob(Counted(6));
        c.reset();
        CHECK_EQ(Counted::live, 0);
        c.emplace_blob(Counted(7));
        Cell t(kLong);
        c = std::move(t);
        CHECK_EQ(Counted::live, 0);
        CHECK_EQ(c.as_text(), kLong);
        { Cell inner(Counted(8)); }
        CHECK_EQ(Counted::live, 0);
        c.emplace_blob(Counted(9));
    }
    CHECK_EQ(Counted::live, 0);
}

using Model = std::variant<std::monostate, std::int64_t, std::string, int, double>;

static bool same(const Cell& c, const Model& m) {
    switch (m.index()) {
    case 0: return c.kind() == Kind::Empty;
    case 1: return c.kind() == Kind::Int && c.as_int() == std::get<1>(m);
    case 2: return c.kind() == Kind::Text && c.as_text() == std::get<2>(m);
    case 3: return c.kind() == Kind::Blob && c.as_blob().value == std::get<3>(m);
    default: return c.kind() == Kind::Mat && c.as_mat() == mat(std::get<4>(m)) && aligned_mat(c);
    }
}

TEST(random_operations_match_a_model) {
    std::mt19937 gen(77);
    {
        std::vector<Cell> cells(6);
        std::vector<Model> model(6);
        int blobs = 0;
        for (int step = 0; step < 6000; ++step) {
            const std::size_t i = gen() % 6, j = gen() % 6;
            const unsigned op = gen() % 9;
            const int v = static_cast<int>(gen() % 100);
            if (op == 0) {
                cells[i].emplace_int(v);
                model[i] = std::int64_t(v);
            } else if (op == 1) {
                cells[i].emplace_text(kLong + std::to_string(v));
                model[i] = kLong + std::to_string(v);
            } else if (op == 2) {
                cells[i].emplace_blob(Counted(v));
                model[i] = v;
            } else if (op == 3) {
                cells[i].emplace_mat(mat(v));
                model[i] = double(v);
            } else if (op == 4) {
                cells[i] = cells[j];
                model[i] = model[j];
            } else if (op == 5) {
                cells[i] = std::move(cells[j]);
                if (i != j) {
                    model[i] = model[j];
                    model[j] = std::monostate{};
                }
            } else if (op == 6) {
                cells[i].swap(cells[j]);
                std::swap(model[i], model[j]);
            } else if (op == 7) {
                cells[i].reset();
                model[i] = std::monostate{};
            } else {
                Cell tmp(cells[i]);
                cells[j] = std::move(tmp);
                model[j] = model[i];
                CHECK(tmp.kind() == Kind::Empty);
            }
            blobs = 0;
            for (std::size_t k = 0; k < 6; ++k) {
                CHECK(same(cells[k], model[k]));
                if (model[k].index() == 3) ++blobs;
            }
            CHECK_EQ(Counted::live, blobs);
        }
    }
    CHECK_EQ(Counted::live, 0);
}

TEST_MAIN
