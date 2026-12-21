#include "transport/bus_framing.hpp"

#include <stdexcept>

namespace {
void Require(bool ok) {
    if (!ok) throw std::runtime_error("slot observation framing");
}
}  // namespace

int main() {
    using namespace transport;
    BusOpen open;
    const auto legacy = EncodeBusOpen(open);
    Require(legacy.size() == 20);
    open.slot_observations = true;
    auto extended = EncodeBusOpen(open);
    Require(extended.size() == legacy.size() + 1);
    BusOpen decoded;
    Require(DecodeBusOpen(extended.data(), extended.size(), decoded) && decoded.slot_observations);
    Require(DecodeBusOpen(legacy.data(), legacy.size(), decoded) && !decoded.slot_observations);
    extended.back() = 2;
    Require(!DecodeBusOpen(extended.data(), extended.size(), decoded));
    extended.back() = 1;
    extended.push_back(1);
    Require(!DecodeBusOpen(extended.data(), extended.size(), decoded));

    BusTick tick;
    tick.slots.resize(2);
    tick.slots[0].slot_id = 1;
    tick.slots[1].slot_id = 2;
    const auto common = EncodeBusTick(tick);
    Require(common.size() == 40 && common[27] == 0);
    auto& idle = tick.slots[0];
    idle.observe = false;
    idle.trades.emplace_back().exec_type = BusExecType::Cancel;
    auto arrival = EncodeBusTick(tick);
    Require(arrival[27] == 0x80);
    BusTick got;
    Require(DecodeBusTick(arrival.data(), arrival.size(), got));
    Require(!got.slots[0].observe && got.slots[1].observe);
    Require(got.slots[0].trades.size() == 1 && got.slots[0].trades[0].exec_type == BusExecType::Cancel);
    Require(DecodeBusTick(common.data(), common.size(), got));
    Require(got.slots[0].observe && got.slots[0].trades.empty());
    arrival[27] = 0xff;
    Require(!DecodeBusTick(arrival.data(), arrival.size(), got));
}
