#include "cell.hpp"

#include <stdexcept>
#include <utility>

Cell::Cell(std::int64_t v) {
    new (storage_) std::int64_t(v);
    kind_ = Kind::Int;
}

Cell::Cell(const std::string& s) {
    new (storage_) std::string(s);
    kind_ = Kind::Text;
}

Cell::Cell(const Counted& c) {
    new (storage_) Counted(c);
    kind_ = Kind::Blob;
}

Cell::Cell(const Mat& m) {
    new (storage_) Mat(m);
    kind_ = Kind::Mat;
}

Cell::Cell(const Cell& other) { copy_from(other); }

Cell::Cell(Cell&& other) noexcept { move_from(other); }

Cell::~Cell() { destroy(); }

// Destroys the held object, if any, and leaves the cell Empty.
void Cell::destroy() noexcept {
    switch (kind_) {
    case Kind::Text:
        ptr<std::string>()->~basic_string();
        break;
    case Kind::Blob:
        ptr<Counted>()->~Counted();
        break;
    default:
        break;
    }
    kind_ = Kind::Empty;
}

// Requires that this cell holds no object.
void Cell::copy_from(const Cell& other) {
    switch (other.kind_) {
    case Kind::Int:
        new (storage_) std::int64_t(*other.ptr<std::int64_t>());
        break;
    case Kind::Text:
        new (storage_) std::string(*other.ptr<std::string>());
        break;
    case Kind::Blob:
        new (storage_) Counted(*other.ptr<Counted>());
        break;
    case Kind::Mat:
        new (storage_) Mat(*other.ptr<Mat>());
        break;
    default:
        break;
    }
    kind_ = other.kind_;
}

// Requires that this cell holds no object and is not other.
void Cell::move_from(Cell& other) noexcept {
    switch (other.kind_) {
    case Kind::Int:
        new (storage_) std::int64_t(*other.ptr<std::int64_t>());
        break;
    case Kind::Text:
        new (storage_) std::string(std::move(*other.ptr<std::string>()));
        break;
    case Kind::Blob:
        new (storage_) Counted(std::move(*other.ptr<Counted>()));
        break;
    case Kind::Mat:
        new (storage_) Mat(*other.ptr<Mat>());
        break;
    default:
        break;
    }
    kind_ = other.kind_;
    other.destroy();
}

Cell& Cell::operator=(const Cell& other) {
    if (this == &other) return *this;
    if (kind_ == other.kind_) {
        switch (kind_) {
        case Kind::Int:
            *ptr<std::int64_t>() = *other.ptr<std::int64_t>();
            break;
        case Kind::Text:
            *ptr<std::string>() = *other.ptr<std::string>();
            break;
        case Kind::Blob:
            *ptr<Counted>() = *other.ptr<Counted>();
            break;
        case Kind::Mat:
            *ptr<Mat>() = *other.ptr<Mat>();
            break;
        default:
            break;
        }
        return *this;
    }
    destroy();
    kind_ = Kind::Valueless;
    copy_from(other);
    return *this;
}

Cell& Cell::operator=(Cell&& other) noexcept {
    if (this == &other) return *this;
    destroy();
    move_from(other);
    return *this;
}

std::int64_t& Cell::emplace_int(std::int64_t v) {
    destroy();
    new (storage_) std::int64_t(v);
    kind_ = Kind::Int;
    return *ptr<std::int64_t>();
}

std::string& Cell::emplace_text(const std::string& s) {
    std::string copy(s);
    destroy();
    new (storage_) std::string(std::move(copy));
    kind_ = Kind::Text;
    return *ptr<std::string>();
}

Counted& Cell::emplace_blob(const Counted& c) {
    Counted copy(c);
    destroy();
    new (storage_) Counted(std::move(copy));
    kind_ = Kind::Blob;
    return *ptr<Counted>();
}

Mat& Cell::emplace_mat(const Mat& m) {
    const Mat copy = m;
    destroy();
    new (storage_) Mat(copy);
    kind_ = Kind::Mat;
    return *ptr<Mat>();
}

void Cell::reset() noexcept { destroy(); }

void Cell::require(Kind k) const {
    if (kind_ != k) throw std::logic_error("Cell: wrong alternative");
}

std::int64_t& Cell::as_int() {
    require(Kind::Int);
    return *ptr<std::int64_t>();
}
const std::int64_t& Cell::as_int() const {
    require(Kind::Int);
    return *ptr<std::int64_t>();
}
std::string& Cell::as_text() {
    require(Kind::Text);
    return *ptr<std::string>();
}
const std::string& Cell::as_text() const {
    require(Kind::Text);
    return *ptr<std::string>();
}
Counted& Cell::as_blob() {
    require(Kind::Blob);
    return *ptr<Counted>();
}
const Counted& Cell::as_blob() const {
    require(Kind::Blob);
    return *ptr<Counted>();
}
Mat& Cell::as_mat() {
    require(Kind::Mat);
    return *ptr<Mat>();
}
const Mat& Cell::as_mat() const {
    require(Kind::Mat);
    return *ptr<Mat>();
}

void Cell::swap(Cell& other) noexcept {
    if (this == &other) return;
    Cell tmp(std::move(other));
    other = std::move(*this);
    *this = std::move(tmp);
}

bool operator==(const Cell& a, const Cell& b) {
    if (a.kind_ != b.kind_) return false;
    switch (a.kind_) {
    case Cell::Kind::Int:
        return *a.ptr<std::int64_t>() == *b.ptr<std::int64_t>();
    case Cell::Kind::Text:
        return *a.ptr<std::string>() == *b.ptr<std::string>();
    case Cell::Kind::Blob:
        return a.ptr<Counted>()->value == b.ptr<Counted>()->value;
    case Cell::Kind::Mat:
        return *a.ptr<Mat>() == *b.ptr<Mat>();
    default:
        return true;
    }
}

