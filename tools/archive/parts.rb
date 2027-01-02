# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "notices"

# The parts that others hold: what each is, where the archive's programs have it, its
# license, where its source is, and the files with its terms, below the pinned sources
# (NAME/), the documents of a package of OCaml's as it is installed (package/NAME/), the
# Arm toolchain (toolchain/) or this directory (here/); in a pattern also below the build
# directory (built/), for what a part's own build makes of it.
#
# Which firmware has a part, and whether the site has it, is no fact of this table.  The
# list of the sources that each is linked from says it, by the patterns in from: the first
# that fits a file names its part.  For a package of OCaml's, dune says it.
module Parts
  def self.part(name, where, license, source, id, terms, **rest)
    Notices::Part.new(name:, where:, license:, source:, id:, terms:, **rest)
  end
  private_class_method :part

  ALL = [
    part(
      "OCaml's runtime and standard library", %w[bin/smlmc],
      "LGPL-2.1 with an exception for programs linked with it",
      "https://github.com/ocaml/ocaml", "ocaml", %w[package/ocaml/LICENSE], packages: %w[ocaml unix]
    ),
    part(
      "menhirLib", %w[bin/smlmc], "LGPL-2.0 with an exception for programs linked with it",
      "https://gitlab.inria.fr/fpottier/menhir", "menhirLib", %w[package/menhirLib/LICENSE],
      packages: %w[menhirLib]
    ),
    part(
      "otoml", %w[bin/smlmc], "MIT", "https://github.com/dmbaturin/otoml", "otoml",
      %w[package/otoml/LICENSE], packages: %w[otoml]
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
      %w[llvm-builtins/compiler-rt/LICENSE.TXT],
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
      %w[zephyr/LICENSE], from: %w[zephyr/* built/zephyr*/*/zephyr/include/generated/* built/zephyr*/*/zephyr/isr_tables.c
               built/zephyr*/*/zephyr/misc/generated/*]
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
      "Espressif's hal_espressif, with Cadence's headers for the Xtensa core", [], "Apache-2.0 and MIT, file by file",
      "https://github.com/zephyrproject-rtos/hal_espressif", "hal_espressif",
      %w[hal_espressif/LICENSE], from: %w[hal_espressif/*],
      # A file whose notice an empty line divides has the address in the second part alone.
      grants: %r{Licensed under the Apache License, Version 2\.0|apache\.org/licenses/LICENSE-2\.0}
    ),
    part(
      "Espressif's libraries for the radio of the ESP32-S3, which it gives without their source", [], "Apache-2.0",
      "https://github.com/espressif/esp32c3-bt-lib and https://github.com/espressif/esp-phy-lib", "espressif-radio",
      %w[hal_espressif/zephyr/blobs/license.txt], from: %w[btdm_app/* btbb/* phy/*]
    ),
    part(
      "newlib, its headers in Espressif's compiler", [], "BSD and the like, file by file",
      "https://github.com/espressif/newlib-esp32", "newlib",
      %w[xtensa-esp-elf/share/licenses/newlib/COPYING.NEWLIB], from: %w[xtensa-esp-elf/xtensa-esp-elf/include/*]
    ),
    part(
      "libgcc, the run-time library of GCC", [],
      "GPL-3.0-or-later with the GCC Runtime Library Exception, for programs linked with it",
      "https://gcc.gnu.org, and for the ESP32-S3 https://github.com/espressif/gcc", "libgcc",
      %w[zephyr/LICENSES/GCC-exception-3.1.txt zephyr/LICENSES/GPL-3.0-or-later.txt],
      from: %w[arm-gnu-toolchain/lib/gcc/*/libgcc.a xtensa-esp-elf/lib/gcc/*/libgcc.a]
    ),
  ].freeze

  # What the site of the page has beside these: wasm_of_ocaml links its runtime into the
  # page's compiler, and that runtime has a module of C with the work of others.
  PAGE = [
    part(
      "zstd, its decoder", [], "BSD-3-Clause, of the two that it offers", "https://github.com/facebook/zstd", "zstd",
      %w[zstd/LICENSE], from: %w[js_of_ocaml/runtime/wasm/c/zstddeclib.c], grants: "licensed under both the BSD-style license"
    ),
    part(
      "BLAKE2, its reference code", [], "Apache-2.0, of the three that it offers", "https://github.com/BLAKE2/BLAKE2",
      "blake2", %w[here/notices/Apache-2.0.txt], from: %w[js_of_ocaml/runtime/wasm/c/blake2b-ref.c js_of_ocaml/runtime/wasm/c/blake2.h
                                                    js_of_ocaml/runtime/wasm/c/blake2-impl.h],
      grants: "CC0, the OpenSSL Licence, or the Apache Public License 2.0"
    ),
    part(
      "js_of_ocaml, with the runtime of wasm_of_ocaml", [], "LGPL-2.1-or-later with an exception for programs linked with it",
      "https://github.com/ocsigen/js_of_ocaml", "js_of_ocaml", %w[package/js_of_ocaml/LICENSE],
      packages: %w[js_of_ocaml js_of_ocaml-compiler.runtime], from: %w[js_of_ocaml/runtime/wasm/*],
      grants: "GNU Lesser General Public License as published by the Free Software Foundation, with linking exception"
    ),
  ].freeze
end
