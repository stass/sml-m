# Findings of the fuzz target of what a computer writes over the air

Inputs that once broke a promise of the loader of the board that a button opens and whose console has links that end (`runtime/test/fuzz_loader.h`, built over that board's tables), one file each, as `make soak` found them. A zero byte is the end of a link. `test_button_loader` reads every file here on every run of the runtime's tests.
