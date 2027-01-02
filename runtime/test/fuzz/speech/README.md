# Findings of the speech codec's fuzz target

Inputs that once broke a promise of the codec of recorded speech (`runtime/test/fuzz_speech.h`), one file each, as `make soak` found them. `test_speech` reads every file here on every run of the runtime's tests.
