# Findings of the fuzz target of what a board hears

Inputs that once broke a promise of messages between boards (`runtime/test/fuzz_radio_message.h`), one file each, as `make soak` found them. `test_radio_message` reads every file here on every run of the runtime's tests.
