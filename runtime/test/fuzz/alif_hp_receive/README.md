# Findings of fuzz_alif_hp_receive

Inputs that once broke a promise of how the Alif DevKit's port receives the runner's line (`runtime/ports/alif-hp/fuzz_receive.h`), one file each, as `make soak` found them. `alif_hp_receive_fuzz` replays each.
