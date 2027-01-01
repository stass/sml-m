# Findings of the fuzz target of the log of rows

Inputs that once broke a promise of the reader of rows (`runtime/test/fuzz_rows.h`), one file each, as `make soak` found them. `test_rows` runs every file here on every run of the runtime's tests.
