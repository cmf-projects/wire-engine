#include "transport/bus_framing.hpp"

#include <stdexcept>
#include <string_view>

namespace {
void Require(bool ok) {
    if (!ok) throw std::runtime_error("slot observation framing");
}
}  // namespace

int main() {
    using namespace transport;
    // A client built against the observation-only draft must stay in legacy mode.
    Require(std::string_view(kSlotObservations) == "slot_observations=true,market_drain=true");
    BusOpen open;
    const auto legacy = EncodeBusOpen(open);
    Require(legacy.size() == 20);
    open.slot_observations = true;
    auto extended = EncodeBusOpen(open);
    Require(extended.size() == legacy.size() + 1 && extended.back() == 0x03);
    BusOpen decoded;
    Require(DecodeBusOpen(extended.data(), extended.size(), decoded) && decoded.slot_observations);
    Require(DecodeBusOpen(legacy.data(), legacy.size(), decoded) && !decoded.slot_observations);
    for (auto trailer : {0, 1, 2, 4, 255}) {
        extended.back() = static_cast<std::uint8_t>(trailer);
        Require(!DecodeBusOpen(extended.data(), extended.size(), decoded));
    }
    extended.back() = 0x03;
    extended.push_back(1);
    Require(!DecodeBusOpen(extended.data(), extended.size(), decoded));

    BusTick tick;
    tick.slots.resize(2);
    tick.slots[0].slot_id = 1;
    tick.slots[1].slot_id = 2;
    // Legacy payload: timestamp 0, no shared books, two empty slots with IDs 1 and 2.
    std::vector<std::uint8_t> common(40, 0);
    common[12] = 2;
    common[16] = 1;
    common[28] = 2;
    Require(EncodeBusTick(tick) == common);
    auto& idle = tick.slots[0];
    idle.observe = false;
    idle.trades.emplace_back().exec_type = BusExecType::Cancel;
    auto arrival = EncodeBusTick(tick);
    Require(arrival[27] == 0x80);
    BusTick got;
    Require(DecodeBusTick(arrival.data(), arrival.size(), got));
    Require(!got.market_drain && !got.slots[0].observe && got.slots[1].observe);
    Require(got.slots[0].trades.size() == 1 && got.slots[0].trades[0].exec_type == BusExecType::Cancel);

    // The drain flag is independent of the observation and execution report flags.
    tick.market_drain = true;
    auto drain = EncodeBusTick(tick);
    auto expected = arrival;
    expected[15] = 0x80;
    Require(drain == expected);
    Require(DecodeBusTick(drain.data(), drain.size(), got));
    Require(got.market_drain && got.slots.size() == 2);
    Require(!got.slots[0].observe && got.slots[1].observe);
    Require(got.slots[0].trades.size() == 1 && got.slots[0].trades[0].exec_type == BusExecType::Cancel);

    // Reuse the same buffers across drain and legacy ticks.
    auto* storage = got.slots.data();
    Require(DecodeBusTick(common.data(), common.size(), got));
    Require(!got.market_drain && got.slots.data() == storage);
    Require(got.slots[0].observe && got.slots[0].trades.empty());
    EncodeBusTickInto(got, drain);
    Require(drain == common);
    drain[15] = 0x80;
    Require(DecodeBusTick(drain.data(), drain.size(), got));
    Require(got.market_drain && got.slots[0].observe && got.slots[1].observe);
    drain[12] = 3;
    Require(!DecodeBusTick(drain.data(), drain.size(), got));
    arrival[27] = 0xff;
    Require(!DecodeBusTick(arrival.data(), arrival.size(), got));
}
