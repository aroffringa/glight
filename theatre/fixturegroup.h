#ifndef THEATRE_FIXTURE_GROUP_H_
#define THEATRE_FIXTURE_GROUP_H_

#include <algorithm>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "fixture.h"
#include "folderobject.h"

#include <sigc++/connection.h>

namespace glight::theatre {

class FixtureGroup : public FolderObject {
 public:
  FixtureGroup() = default;
  FixtureGroup(const std::string& name) : FolderObject(name) {}
  ~FixtureGroup() { Clear(); }

  FixtureGroup(const FixtureGroup&) = delete;
  FixtureGroup& operator=(const FixtureGroup&) = delete;

  const std::vector<system::ObservingPtr<theatre::Fixture>>& Fixtures() const {
    return ordered_fixtures_;
  }

  void Clear() {
    for (auto& [fixture, connection] : fixtures_) {
      connection.disconnect();
    }
    fixtures_.clear();
    ordered_fixtures_.clear();
  }

  bool Append(const system::ObservingPtr<theatre::Fixture>& fixture) {
    const auto [new_item, is_added] = fixtures_.emplace(
        std::piecewise_construct, std::forward_as_tuple(fixture), std::forward_as_tuple());
    if (is_added) {
      new_item->second = fixture->SignalDelete().connect([this, fixture]() { Remove(fixture); });
      ordered_fixtures_.push_back(fixture);
    }
    return is_added;
  }

  bool Remove(const system::ObservingPtr<theatre::Fixture>& fixture) {
    const auto item = fixtures_.find(fixture);
    if (item != fixtures_.end()) {
      item->second.disconnect();
      fixtures_.erase(item);

      const std::vector<system::ObservingPtr<theatre::Fixture>>::const_iterator ordered_item =
          std::find(ordered_fixtures_.begin(), ordered_fixtures_.end(), fixture);
      assert(ordered_item != ordered_fixtures_.end());
      ordered_fixtures_.erase(ordered_item);
      return true;
    } else {
      return false;
    }
  }

  bool Contains(const system::ObservingPtr<theatre::Fixture>& fixture) {
    return fixtures_.contains(fixture);
  }

  size_t Size() const { return fixtures_.size(); }

  bool Empty() const { return fixtures_.empty(); }

 private:
  std::map<system::ObservingPtr<theatre::Fixture>, sigc::connection> fixtures_;
  std::vector<system::ObservingPtr<theatre::Fixture>> ordered_fixtures_;
};

}  // namespace glight::theatre

#endif
