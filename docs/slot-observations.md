# Slot observations and market drain

For a legacy `CreateQueues`, the venue advertises both flags in a successful `CreateAck` by setting
`message` to exactly `slot_observations=true,market_drain=true` (`kSlotObservations`).
The client opts in by setting `BusOpen::slot_observations` to true. This appends
one byte, `0x03`, after the last slot configuration. Partial and unknown trailers
are invalid.

If the announcement is missing or unrecognized, including the earlier
`slot_observations=true` draft, the client sends the original Open without a
trailer. Without opt-in the venue sends every slot with `observe = true` and
every tick with `market_drain = false`. The resulting bytes match the original
frame format.

## Book source timestamps

To request source times, set `CreateQueues::source_timestamps`. This appends
one byte, `0x04`, after the population ID on UDS. The decoder accepts only
that byte or an empty trailer. Older venues reject the extended payload.
On success the venue returns `kSourceTimestamps` in `CreateAck::message`,
exactly `slot_observations=true,market_drain=true,source_timestamps=true`.
This also advertises both Tick flags. The Open format stays unchanged.

Each shared or per-slot book carries its own presence bit. When bit 7 of the
patch kind is set, a little-endian `u64` source time in nanoseconds follows
the kind, before the bid count. The low seven bits encode the patch kind.
The decoder accepts zero and rejects times later than `Tick.pop_ts_ns`.
When the bit is clear the original layout applies and `source_ts_ns` is absent.

## Tick processing

| Field | Wire encoding | Meaning when bit 31 is set |
| --- | --- | --- |
| Tick slot count | Lower 31 bits count slots | `market_drain = true` for the entire population |
| Slot trade count | Lower 31 bits count reports | `observe = false` for this slot |

The final common market observation still has `market_drain = false`. All
later ticks carry `market_drain = true`, even if no client submitted a batch
on that final observation. A slot can observe its own order arrival during
drain. Apply books and execution reports, including cancellations on idle
slots, and send only `Advance` until `End`. New orders require both
`observe = true` and `market_drain = false`.

The successful `OrdersAck` message `market_eof=true` remains available to
clients using the original framing. It can only arrive in response to a batch.
