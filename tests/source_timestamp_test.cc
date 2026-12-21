#include "transport/bus_framing.hpp"
#include "transport/uds_framing.hpp"

#include <source_location>
#include <stdexcept>
#include <string_view>

namespace {
using namespace transport;

void Require(bool ok, std::source_location where = std::source_location::current()) {
    if (!ok) throw std::runtime_error("source timestamp framing at line " + std::to_string(where.line()));
}

void TestCreateQueues() {
    Require(std::string_view(kSourceTimestamps) ==
            "slot_observations=true,market_drain=true,source_timestamps=true");
    const std::vector<std::uint8_t> legacy{1, 0, 0, 0, 'P'};
    Require(EncodeCreateQueues({"P"}) == legacy);
    auto request = legacy;
    request.push_back(0x04);
    Require(EncodeCreateQueues({"P", true}) == request);
    CreateQueues got;
    Require(DecodeCreateQueues(request.data(), request.size(), got));
    Require(got.population_id == "P" && got.source_timestamps);
    Require(DecodeCreateQueues(legacy.data(), legacy.size(), got) && !got.source_timestamps);
    request.push_back(0x04);
    Require(!DecodeCreateQueues(request.data(), request.size(), got));
    request.pop_back();
    for (auto marker : {0, 1, 3, 5, 255}) {
        request.back() = static_cast<std::uint8_t>(marker);
        Require(!DecodeCreateQueues(request.data(), request.size(), got));
    }
}

void TestBooks() {
    const std::vector<std::uint8_t> legacy{
        9, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0,         // time, shared book count
        1, 0, 0, 0, 'A', 1, 0, 0, 0, 0, 0, 0, 0, 0, // keyframe
        1, 0, 0, 0, 7, 0, 0, 0, 1, 0, 0, 0,         // slot count, id, book count
        1, 0, 0, 0, 'B', 2, 0, 0, 0, 0, 0, 0, 0, 0, // diff
        0, 0, 0, 0,                                 // trade count
    };
    BusTick tick;
    tick.pop_ts_ns = 9;
    tick.n_books = 1;
    tick.books.push_back({"A", BusBookPatchKind::Keyframe, {}, {}});
    auto& slot = tick.slots.emplace_back();
    slot.slot_id = 7;
    slot.n_books = 1;
    slot.books.push_back({"B", BusBookPatchKind::Diff, {}, {}});
    Require(EncodeBusTick(tick) == legacy);

    tick.books[0].source_ts_ns = 0;
    slot.books[0].source_ts_ns = 9;
    auto expected = legacy;
    expected[43] = 0x82;
    expected.insert(expected.begin() + 44, {9, 0, 0, 0, 0, 0, 0, 0});
    expected[17] = 0x81;
    expected.insert(expected.begin() + 18, 8, 0);
    Require(EncodeBusTick(tick) == expected);
    BusTick got;
    for (std::size_t length = 0; length < expected.size(); ++length) {
        Require(!DecodeBusTick(expected.data(), length, got));
    }
    Require(DecodeBusTick(expected.data(), expected.size(), got));
    Require(got.books[0].source_ts_ns == 0 && got.slots[0].books[0].source_ts_ns == 9);
    Require(got.books[0].kind == BusBookPatchKind::Keyframe);
    Require(got.slots[0].books[0].kind == BusBookPatchKind::Diff);
    for (auto* book : {&tick.books[0], &slot.books[0]}) {
        auto saved = book->source_ts_ns;
        book->source_ts_ns = 10;
        auto future = EncodeBusTick(tick);
        Require(!DecodeBusTick(future.data(), future.size(), got));
        book->source_ts_ns = saved;
    }

    // Mix stamped and unstamped books in both live prefixes.
    tick.pop_ts_ns = 1ull << 40;
    tick.market_drain = true;
    slot.observe = false;
    for (auto* books : {&tick.books, &slot.books}) {
        books->push_back({"C", BusBookPatchKind::Diff, {{{5, 0}, 1}}, {}});
        books->push_back({"D", BusBookPatchKind::Keyframe, {}, {{{7, 0}, 2}}, tick.pop_ts_ns - 1});
    }
    tick.n_books = slot.n_books = 3;
    auto mixed = EncodeBusTick(tick);
    Require(DecodeBusTick(mixed.data(), mixed.size(), got));
    Require(got.market_drain && !got.slots[0].observe);
    for (const auto* books : {&got.books, &got.slots[0].books}) {
        Require(!(*books)[1].source_ts_ns && (*books)[2].source_ts_ns == tick.pop_ts_ns - 1);
    }
    Require(EncodeBusTick(got) == mixed);

    // The same storage now holds one legacy update and two inactive entries.
    Require(DecodeBusTick(legacy.data(), legacy.size(), got));
    Require(got.n_books == 1 && got.slots[0].n_books == 1);
    for (const auto* books : {&got.books, &got.slots[0].books}) {
        Require(books->size() == 3);
        for (const auto& book : *books) Require(!book.source_ts_ns);
    }
    Require(EncodeBusTick(got) == legacy);
}
}  // namespace

int main() {
    TestCreateQueues();
    TestBooks();
}
