# Notification delete/reconfigure regression

Deleting an instance immediately after disabling it can overlap the asynchronous
configuration worker. The worker used to rebuild the disabled instance while the
API deleted its category tree. A missing child-category response then escaped
`setupDeliveryExtra` as an exception pointer and aborted the service. Catching that
exception alone did not prevent concurrent category creation/deletion.

Serialize API create/delete and queued configuration processing with the manager's
configuration mutex (acquired before the instance mutex). Remember explicitly
deleted names until an explicit API create permits reuse, so stale queued events
cannot rebuild instances after zombie collection. Extra-delivery setup also
returns failure and releases exception pointers; failed setup marks its partial
instance for cleanup. The mutex covers configuration operations, not delivery.

The deleted-name set is process-local, retains one entry per distinct deleted
notification name until recreation or service restart, and is not persistent
state or a limit on concurrent deliveries.

Build the service and unit target against the same Fledge source/libraries:

```sh
cmake -S . -B build -DFLEDGE_SRC=/path/to/fledge -DFLEDGE_INSTALL=/usr/local/fledge
cmake --build build --parallel 2
cmake -S tests/unit/C/services/notification -B test-build \
  -DFLEDGE_SRC=/path/to/fledge -DFLEDGE_INSTALL=/usr/local/fledge
cmake --build test-build --parallel 2
./test-build/RunTests --gtest_repeat=1 --gtest_shuffle=0
./test-build/RunTests --gtest_filter='NotificationManager.*' --gtest_repeat=50
```

The runner retains its existing repeat/shuffle defaults but accepts explicit
Google Test flags. New manager tests run in child processes because the manager
is a process-wide singleton.

For a disposable, loopback-only full-service lab with the official `asset`
delivery plugin and built-in `Threshold` rule:

1. Create a disabled synthetic notification, configure its rule and delivery,
   then enable it.
2. Disable it and immediately delete it. Repeat with fresh names; check the
   catalog remains reachable and the notification list stays empty.
3. Recreate one deleted name and verify a synthetic trigger/clear callback pair.
4. Repeat cleanup with another delivery plugin, using fresh output files if it
   refuses to overwrite files. Verify the worker PID does not change.

These checks do not require or establish physical-device or release-matrix
compatibility. Keep original and intermediate failure logs separate from passing
candidate receipts.
