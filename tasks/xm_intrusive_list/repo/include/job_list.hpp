#pragma once
#include <cstddef>
#include <functional>
#include <vector>

#include "list_hook.hpp"

// A unit of work. It can sit in at most one JobList at a time. Copying a Job
// copies id and priority but never list membership; moving a Job moves its
// membership too (see ListHook).
struct Job : ListHook {
    int id = 0;
    int priority = 0;
    Job() = default;
    Job(int id_, int priority_) : id(id_), priority(priority_) {}
};

// An ordered list of jobs it does not own. Jobs are created and destroyed by
// the caller; a job that is destroyed, or moved from, while in a list leaves
// the list by itself (through its hook), and the list stays consistent.
//
// - "j is in this list" always means in this very list, not in some list.
// - push_front, push_back and insert_before accept a job that is already in
//   a list, this one or another: it leaves that place and ends up at the new
//   one. The other jobs keep their relative order.
// - insert_before(pos, j) puts j directly before pos. It throws
//   std::invalid_argument, changing nothing, when pos is not in this list.
//   When pos and j are the same job, nothing changes.
// - remove(j) takes j out and returns true; when j is not in this list it
//   returns false and changes nothing anywhere.
// - remove_if takes out every job the predicate accepts and returns how many.
// - A job taken out by remove or remove_if is unlinked afterwards.
// - splice_back(other) moves all jobs of other, in order, to the end of this
//   list and leaves other empty. Splicing a list into itself changes nothing.
// - sort_by_priority orders the jobs by ascending priority; jobs of equal
//   priority keep the order they had. No job is copied or moved in memory.
// - When a list is destroyed its jobs stay alive and are all unlinked.
// - A move-constructed list holds the source's jobs in the same order; the
//   source is left empty and usable. This holds for an empty source too.
// - front, back, next and prev return nullptr when there is no such job.
class JobList {
public:
    JobList() noexcept;
    ~JobList();
    JobList(JobList&& o) noexcept;
    JobList(const JobList&) = delete;
    JobList& operator=(const JobList&) = delete;
    JobList& operator=(JobList&&) = delete;

    bool empty() const noexcept { return head_.next == &head_; }
    std::size_t size() const noexcept;
    bool contains(const Job& j) const noexcept;

    Job* front() const noexcept;
    Job* back() const noexcept;
    // The job after / before j, which must be in this list.
    Job* next(const Job& j) const noexcept;
    Job* prev(const Job& j) const noexcept;

    void push_front(Job& j) noexcept;
    void push_back(Job& j) noexcept;
    void insert_before(Job& pos, Job& j);
    bool remove(Job& j) noexcept;
    std::size_t remove_if(const std::function<bool(const Job&)>& pred);
    void splice_back(JobList& other) noexcept;
    void sort_by_priority() noexcept;

    // The ids front to back, and back to front.
    std::vector<int> ids() const;
    std::vector<int> ids_reversed() const;

private:
    ListHook head_;  // sentinel
};

