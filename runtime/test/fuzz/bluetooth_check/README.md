# Findings of the fuzz target of a board's check of its radio

Inputs that once broke a promise of the check (`runtime/test/fuzz_bluetooth_check.h`), one file each, as `make soak` found them. `test_bluetooth_check` reads every file here on every run of the runtime's tests.
