#include "job_list.hpp"

#include <stdexcept>

static Job* as_job(ListHook* h) { return static_cast<Job*>(h); }

JobList::JobList() noexcept { head_.prev = head_.next = &head_; }

JobList::~JobList() {
}

JobList::JobList(JobList&& o) noexcept {
    head_.prev = head_.next = &head_;
    head_.next = o.head_.next;
    head_.prev = o.head_.prev;
    head_.next->prev = &head_;
    head_.prev->next = &head_;
    o.head_.prev = o.head_.next = &o.head_;
}

std::size_t JobList::size() const noexcept {
    std::size_t n = 0;
    for (const ListHook* h = head_.next; h != &head_; h = h->next) ++n;
    return n;
}

bool JobList::contains(const Job& j) const noexcept {
    for (const ListHook* h = head_.next; h != &head_; h = h->next) {
        if (h == &j) return true;
    }
    return false;
}

Job* JobList::front() const noexcept { return empty() ? nullptr : as_job(head_.next); }
Job* JobList::back() const noexcept { return empty() ? nullptr : as_job(head_.prev); }
Job* JobList::next(const Job& j) const noexcept { return j.next == &head_ ? nullptr : as_job(j.next); }
Job* JobList::prev(const Job& j) const noexcept { return j.prev == &head_ ? nullptr : as_job(j.prev); }

void JobList::push_front(Job& j) noexcept {
    j.unlink();
    j.next = head_.next;
    j.prev = &head_;
    head_.next = &j;
}

void JobList::push_back(Job& j) noexcept {
    j.unlink();
    j.link_before(head_);
}

void JobList::insert_before(Job& pos, Job& j) {
    if (!contains(pos)) throw std::invalid_argument("JobList::insert_before: pos is not in this list");
    j.unlink();
    j.link_before(pos);
}

bool JobList::remove(Job& j) noexcept {
    if (!j.is_linked()) return false;
    j.prev->next = j.next;
    j.next->prev = j.prev;
    return true;
}

std::size_t JobList::remove_if(const std::function<bool(const Job&)>& pred) {
    std::size_t removed = 0;
    ListHook* h = head_.next;
    while (h != &head_) {
        ListHook* following = h->next;
        if (pred(*as_job(h))) {
            h->unlink();
            ++removed;
        }
        h = following;
    }
    return removed;
}

void JobList::splice_back(JobList& other) noexcept {
    if (&other == this || other.empty()) return;
    ListHook* first = other.head_.next;
    ListHook* last = other.head_.prev;
    other.head_.prev = other.head_.next = &other.head_;
    ListHook* tail = head_.prev;
    tail->next = first;
    first->prev = tail;
    last->next = &head_;
    head_.prev = last;
}

void JobList::sort_by_priority() noexcept {
    ListHook* cur = head_.next;
    while (cur != &head_) {
        ListHook* following = cur->next;
        int p = as_job(cur)->priority;
        ListHook* spot = cur->prev;
        while (spot != &head_ && as_job(spot)->priority >= p) spot = spot->prev;
        if (spot != cur->prev) {
            cur->unlink();
            cur->link_before(*spot->next);
        }
        cur = following;
    }
}

std::vector<int> JobList::ids() const {
    std::vector<int> out;
    for (ListHook* h = head_.next; h != &head_; h = h->next) out.push_back(as_job(h)->id);
    return out;
}

std::vector<int> JobList::ids_reversed() const {
    std::vector<int> out;
    for (ListHook* h = head_.prev; h != &head_; h = h->prev) out.push_back(as_job(h)->id);
    return out;
}

