# M11 Channels

## Bounded Synchronized FIFO (`VssChannelBox`)

- **Type**: `Channel[T]` (`Send + Sync` iff `T: Send`, non-`Copy`).
- **Synchronization**: `CRITICAL_SECTION cs` + `CONDITION_VARIABLE not_full` + `CONDITION_VARIABLE not_empty`.
- **Operations**:
  - `channel_new_i64(cap)` / `channel_new_text(cap)`: allocates bounded ring buffer of `max(1, cap)` slots.
  - `channel_send(view ch, val) -> bool`: blocks while `count == cap && !closed`; returns `false` if closed; copies `elem_size` bytes into ring slot and zeroes sender's `Text` slot (`is_text = 1`) on ownership transfer.
  - `channel_recv(view ch) -> T`: blocks while `count == 0 && !closed`; if closed and empty, zeroes output, sets TLS error `"channel closed while receiving"`, and propagates to `err_bb`.
  - `channel_close(view ch)`: marks `closed = 1` and wakes all blocked senders/receivers (`WakeAllConditionVariable`).
  - `__vss_channel_drop`: drops any unconsumed queued `Text` elements via `__vss_text_drop`, frees buffer, deletes `CRITICAL_SECTION`.
- **Verified**: Producer-consumer `Channel[Text]` FIFO (`m11_channel_text_fifo`, `alloc = 3, drop = 3`), closed-channel send/recv rejection, and unconsumed queued `Text` cleanup (`alloc = 1, drop = 1`) under ASan.
