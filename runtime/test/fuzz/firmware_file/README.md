# Findings of fuzz_firmware_file

Inputs that once broke a promise of how `smlm install` judges a firmware file and the list beside it (`runtime/test/fuzz_firmware_file.h`), one file each, as `make soak` found them; the first byte is the flags. `test_firmware_file` replays each.
