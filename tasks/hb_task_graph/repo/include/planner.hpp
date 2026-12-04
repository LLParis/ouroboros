#pragma once
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "graph.hpp"

// When each file last changed. A name that is absent does not exist.
using Stamps = std::map<std::string, long>;

class MissingSource : public std::runtime_error {
public:
    explicit MissingSource(const std::string& name)
        : std::runtime_error("source '" + name + "' does not exist"), name_(name) {}
    const std::string& name() const { return name_; }

private:
    std::string name_;
};

// What has to be built to bring `goal` up to date.
//
//   P1  Only the goal and the nodes it depends on, directly or indirectly,
//       are looked at. Nothing else can appear in the plan or cause an error.
//   P2  A source among them that does not exist throws MissingSource.
//   P3  A target is stale when it does not exist, when one of its
//       dependencies changed later than the target did, or when one of its
//       dependencies is stale. A dependency that changed at the very time
//       the target did does not make the target stale.
//   P4  The plan is the stale targets, in the order Graph::order_for(goal)
//       gives them.
std::vector<std::string> plan(const Graph& graph, const Stamps& stamps, const std::string& goal);
