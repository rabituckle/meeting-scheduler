-- Apply once to databases created before cancellation notifications.
-- Existing cancellations did not record the original appointment time.
ALTER TABLE bookings
    ADD COLUMN IF NOT EXISTS cancelled_slot_start_ts BIGINT,
    ADD COLUMN IF NOT EXISTS cancelled_slot_end_ts BIGINT;
