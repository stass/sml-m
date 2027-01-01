# Findings of the store's fuzz target

Inputs that once broke a promise of the store's readers and writer (`runtime/test/fuzz_store.h`), one file each, as `make soak` found them. `test_store` runs every file here on every run of the runtime's tests.
