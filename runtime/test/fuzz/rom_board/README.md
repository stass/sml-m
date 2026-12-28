# Findings of fuzz_rom_board

Inputs that once broke a promise of what `smlm` does with what an ESP32-S3's loader says (`runtime/test/fuzz_rom_board.h`), one file each, as `make soak` found them; the first byte is the flags. `test_rom_board` replays each.
