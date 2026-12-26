# Findings of a Bluetooth characteristic's fuzz target

Inputs that once parted a characteristic from the model of its fuzz target (`runtime/test/fuzz_characteristic.h`), one file each, as `make soak` found them. `test_characteristic` reads every file here on every run of the runtime's tests.
