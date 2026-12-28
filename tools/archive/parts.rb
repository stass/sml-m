# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "notices"

# The parts of an archive that others hold: what each is, where the programs have it,
# its license, where its source is, and the files with its terms, below the pinned
# sources (NAME/), the Arm toolchain (toolchain/) or this directory (here/); in a pattern
# also below the build directory (built/), for what a part's own build makes of it.  Which
# firmware has a part is no fact of this table: a firmware's own list of sources says it,
# by the patterns in from, of which the first that fits a file names its part.
module Parts
  def self.part(name, where, license, source, id, terms, **rest)
    Notices::Part.new(name:, where:, license:, source:, id:, terms:, **rest)
  end
  private_class_method :part

  ALL = [
    part(
      "OCaml's runtime and standard library", %w[bin/smlmc],
      "LGPL-2.1 with an exception for programs linked with it",
      "https://github.com/ocaml/ocaml", "ocaml", %w[here/notices/ocaml.txt], packages: %w[unix]
    ),
    part(
      "menhirLib", %w[bin/smlmc], "LGPL-2.0 with an exception for programs linked with it",
      "https://gitlab.inria.fr/fpottier/menhir", "menhirLib", %w[here/notices/menhirLib.txt],
      packages: %w[menhirLib]
    ),
    part(
      "otoml", %w[bin/smlmc], "MIT", "https://github.com/dmbaturin/otoml", "otoml",
      %w[here/notices/otoml.txt], packages: %w[otoml]
    ),
    part(
      "picotool, with clipp, JSON for Modern C++, littlefs, oofatfs and whereami",
      %w[bin/picotool], "BSD-3-Clause; the others MIT, BSD-3-Clause and FatFs's",
      "https://github.com/raspberrypi/picotool", "picotool",
      %w[picotool/LICENSE.TXT picotool/clipp/LICENSE picotool/lib/nlohmann_json/LICENSE.MIT
         picotool/lib/littlefs/LICENSE.md picotool/lib/oofatfs/LICENSE
         here/notices/whereami.txt]
    ),
    part(
      "libusb", %w[lib/ source/libusb/], "LGPL-2.1-or-later", "https://libusb.info",
      "libusb", %w[libusb/AUTHORS libusb/COPYING]
    ),
    part(
      "CMSIS-Core", [], "Apache-2.0", "https://github.com/ARM-software/CMSIS_6",
      "cmsis", %w[pico-sdk/src/rp2_common/cmsis/stub/CMSIS/LICENSE.txt],
      from: %w[pico-sdk/src/rp2_common/cmsis/stub/CMSIS/* cmsis_6/*]
    ),
    part(
      "pico-sdk, with a printf by Marco Paland", %w[bin/picotool],
      "BSD-3-Clause; the printf MIT", "https://github.com/raspberrypi/pico-sdk", "pico-sdk",
      %w[pico-sdk/LICENSE.TXT here/notices/printf.txt], from: %w[pico-sdk/* built/runtime/*/ports/rp2/sdk/*]
    ),
    part(
      "TinyUSB", [], "MIT", "https://github.com/hathach/tinyusb", "tinyusb",
      %w[tinyusb/LICENSE], from: %w[tinyusb/*]
    ),
    part(
      "compiler-rt", [], "Apache-2.0 with LLVM exceptions",
      "https://github.com/llvm/llvm-project", "compiler-rt",
      %w[toolchain/third-party-licenses/COMPILER-RT-LICENSE.txt],
      from: %w[toolchain/lib/clang-runtimes/*/libclang_rt.builtins.a llvm-builtins/*]
    ),
    part(
      "picolibc, and newlib, whose functions are among its own", %w[bin/picotool],
      "BSD and the like, file by file", "https://github.com/picolibc/picolibc", "picolibc",
      %w[toolchain/third-party-licenses/picolibc/COPYING.picolibc],
      from: %w[toolchain/lib/clang-runtimes/*/lib/libc.a toolchain/lib/clang-runtimes/*/include/*]
    ),
    part(
      "Zephyr", [], "Apache-2.0", "https://github.com/zephyrproject-rtos/zephyr", "zephyr",
      %w[zephyr/LICENSE], from: %w[zephyr/* built/zephyr/*/zephyr/include/generated/* built/zephyr/*/zephyr/isr_tables.c
               built/zephyr/*/zephyr/misc/generated/*]
    ),
    part(
      "Nordic's hal_nordic, with nrfx", [], "BSD-3-Clause and Apache-2.0, file by file",
      "https://github.com/zephyrproject-rtos/hal_nordic", "hal_nordic",
      %w[zephyr/LICENSES/BSD-3-Clause.txt], from: %w[hal_nordic/*]
    ),
    part(
      "Mbed TLS and TF-PSA-Crypto", [], "Apache-2.0, of the two that they offer",
      "https://github.com/Mbed-TLS", "mbedtls", %w[mbedtls/LICENSE],
      from: %w[mbedtls/* tf-psa-crypto/*]
    ),
    part(
      "libgcc, the run-time library of GCC", [],
      "GPL-3.0-or-later with the GCC Runtime Library Exception, for programs linked with it",
      "https://gcc.gnu.org", "libgcc",
      %w[zephyr/LICENSES/GCC-exception-3.1.txt zephyr/LICENSES/GPL-3.0-or-later.txt],
      from: %w[arm-gnu-toolchain/lib/gcc/*/libgcc.a]
    ),
  ].freeze
end
