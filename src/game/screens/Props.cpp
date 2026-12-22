#include "game/screens/Props.hpp"

#include <algorithm>
#include <utility>

namespace ace::game {

  namespace {

    auto Find(auto& props, PropKind kind, int number) {
      return std::ranges::find_if(props, [kind, number](const Prop& prop) {
        return prop.kind == kind && prop.number == number;
      });
    }

  }  // namespace

  void Props::Advance() {
    before = std::exchange(now, {});
  }

  void Props::Put(const Prop& prop) {
    const auto there = Find(now, prop.kind, prop.number);
    if (there != now.end()) {
      *there = prop;
    } else {
      now.push_back(prop);
    }
  }

  void Props::Remove(PropKind kind, int number) {
    const auto there = Find(now, kind, number);
    if (there != now.end()) {
      now.erase(there);
    }
  }

  void Props::Cut() {
    before.clear();
  }

  const std::vector<Prop>& Props::Now() const {
    return now;
  }

  std::vector<Prop> Props::At(float part) const {
    std::vector<Prop> props = now;
    for (Prop& prop : props) {
      const auto last = Find(before, prop.kind, prop.number);
      if (last != before.end() && !prop.jumps) {
        prop.pose = math::Between(last->pose, prop.pose, part);
      }
    }
    return props;
  }

  void Props::AddTo(Fingerprint& fingerprint) const {
    for (const std::vector<Prop>* const props : {&before, &now}) {
      fingerprint.Add(props->size());
      for (const Prop& prop : *props) {
        fingerprint.Add(static_cast<int>(prop.kind));
        fingerprint.Add(prop.number);
        fingerprint.Add(prop.pose);
        fingerprint.Add(prop.jumps);
      }
    }
  }

}  // namespace ace::game
