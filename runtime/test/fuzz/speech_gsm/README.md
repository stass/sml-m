# Findings of the denser speech codec's fuzz target

Inputs that once broke a promise of the denser codec of recorded speech (`runtime/test/fuzz_speech_gsm.h`), one file each, as `make soak` found them. `test_speech_gsm` reads every file here on every run of the runtime's tests.
