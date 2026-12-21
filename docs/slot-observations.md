# Slot observations and market drain

The venue advertises both flags in a successful `CreateAck` by setting
`message` to exactly `slot_observations=true,market_drain=true` (`kSlotObservations`).
The client opts in by setting `BusOpen::slot_observations` to true. This appends
one byte, `0x03`, after the last slot configuration. Partial and unknown trailers
are invalid.

If the announcement is missing or differs, including the earlier
`slot_observations=true` draft, the client sends the original Open without a
trailer. Without opt-in the venue sends every slot with `observe = true` and
every tick with `market_drain = false`. The resulting bytes match the original
frame format.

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
