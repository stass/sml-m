# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require_relative "esp32s3_code"

# What the check of the ESP32-S3's linked firmware makes of single functions and tables,
# as the disassembler writes them.
class TestEsp32s3Code < Minitest::Test
  LIST = <<~TEXT
    # The start.
    root start
    flash read_part
    efuse revision
  TEXT

  # Each function has an address and what it calls or loads, a table its words.
  FUNCTIONS = {
    "start" => [0x4200_0000, [0x4200_0100]],
    "read_part" => [0x4200_0100, [0x6000_2000]],
    "revision" => [0x4200_0200, [0x6000_7044]],
    "main" => [0x4200_0300, [0x4200_0200]]
  }.freeze
  ROM = { "esp_rom_spiflash_erase_sector" => 0x4000_09fc, "SPI_chip_erase" => 0x4000_0a00, "memspi_host_erase_chip" => 0x4000_0a04,
          "ets_efuse_program" => 0x4000_1fa4, "ets_printf" => 0x4000_05d0 }.freeze

  def firmware(functions = {}, tables = {})
    all = FUNCTIONS.merge(functions)
    code = all.map do |name, (address, reached)|
      lines = reached.map do |at|
        at >= 0x6000_0000 ? "#{address.to_s(16)}:\t21ffff        \tl32r\ta2, 420000fc <x> (#{at.to_s(16)} <y>)" : "#{address.to_s(16)}:\te50000        \tcall8\t#{at.to_s(16)} <z>"
      end
      format("%08x <%s>:\n%s\n", address, name, lines.join("\n"))
    end
    symbols = all.map { |name, (address, _)| format("%08x g     F .text\t00000010 %s", address, name) } +
              ROM.map { |name, address| format("%08x g       *ABS*\t00000000 %s", address, name) } +
              tables.map { |name, (address, words)| format("%08x l     O .rodata\t%08x %s", address, 4 * words.size, name) }
    words = tables.values.flat_map { |address, held| held.each_with_index.map { |word, i| [address + 4 * i, word] } }
    Esp32s3Code::Firmware.new(code.join("\n"), symbols.join("\n"), words)
  end

  def findings(functions: {}, tables: {}, list: LIST)
    Esp32s3Code.findings(firmware(functions, tables), Esp32s3Code.admitted(list))
  end

  def assert_refused(pattern, **given)
    found = findings(**given)
    assert_equal 1, found.size, found.inspect
    assert_match pattern, found.first
  end

  def test_the_start_alone_reaches_flash = assert_empty(findings)

  def test_flash_code_outside_the_start
    assert_refused(/\Astray reaches flash code by the ROM's esp_rom_spiflash_erase_sector/, functions: { "stray" => [0x4200_0400, [ROM["esp_rom_spiflash_erase_sector"]]] })
    assert_refused(/\Astray reaches flash code by the register 0x60003008/, functions: { "stray" => [0x4200_0400, [0x6000_3008]] })
    assert_refused(/\Astray reaches flash code by read_part/, functions: { "stray" => [0x4200_0400, [0x4200_0100]] })
    assert_refused(/\Achip_erase_sector reaches flash code by its name/, functions: { "chip_erase_sector" => [0x4200_0400, []] })
  end

  def test_flash_code_by_a_table
    assert_refused(/\Astray reaches flash code by driver/, functions: { "stray" => [0x4200_0400, [0x6100_0000]] },
                                                       tables: { "driver" => [0x6100_0000, [0, 0x4200_0100]] })
  end

  # Before the first function stand the words that the code loads, and the disassembler
  # reads one or another as a load.  A function that begins there is read as any other.
  def test_words_before_the_first_function
    places = { "_stext" => [0x4210_0000, []], "_image_irom_vaddr" => [0x4210_0000, [0x6000_7000]] }
    assert_empty findings(functions: places)
    assert_refused(/\A_image_irom_vaddr holds the address of the eFuse register 0x60007000/, functions: places.merge("first" => [0x4210_0000, []]))
  end

  # A driver keeps the base of its registers in a table beside its code.
  def test_a_register_in_a_table
    user = { "stray" => [0x4200_0400, [0x6100_0000]] }
    assert_refused(/\Astray reaches flash code by config/, functions: user, tables: { "config" => [0x6100_0000, [7, 0x6000_2000]] })
    assert_refused(/\Aconfig holds the address of the eFuse register 0x60007000/, functions: user, tables: { "config" => [0x6100_0000, [0x6000_7000]] })
    assert_refused(/\Aconfig holds the address of the second USB controller's register/, functions: user, tables: { "config" => [0x6100_0000, [0x6008_0000]] })
  end

  def test_the_routines_of_the_rom_for_flash
    %w[SPI_chip_erase memspi_host_erase_chip].each do |name|
      assert_refused(/\Astray reaches flash code by the ROM's #{name}/, functions: { "stray" => [0x4200_0400, [ROM[name]]] })
    end
  end

  def test_a_root_that_code_calls
    assert_refused(/\Astray calls or names start, which the start alone may/, functions: { "stray" => [0x4200_0400, [0x4200_0000]] })
    assert_empty findings(tables: { "device" => [0x6100_0000, [0x4200_0000]] })
  end

  def test_a_part_that_the_compiler_took_out
    renamed = FUNCTIONS["read_part"]
    found = Esp32s3Code.findings(firmware({ "read_part$constprop$0" => renamed }), Esp32s3Code.admitted(LIST))
    assert_empty found
  end

  def test_efuses_and_the_second_controller
    assert_refused(/\Astray holds the address of the eFuse register 0x60007020/, functions: { "stray" => [0x4200_0400, [0x6000_7020]] })
    assert_refused(/\Astray holds the address of the ROM's ets_efuse_program, which programs eFuses/, functions: { "stray" => [0x4200_0400, [ROM["ets_efuse_program"]]] })
    assert_refused(/\Atable holds the address of the ROM's ets_efuse_program/, tables: { "table" => [0x6100_0000, [ROM["ets_efuse_program"]]] })
    assert_refused(/\Astray holds the address of the second USB controller's register 0x60080000/, functions: { "stray" => [0x4200_0400, [0x6008_0000]] })
  end

  def test_a_table_of_efuses
    table = { "blocks" => [0x6100_0000, [0x6000_7020]] }
    assert_refused(/\Ablocks holds the address of the eFuse register 0x60007020/, tables: table)
    assert_empty(findings(tables: table, list: "#{LIST}efuse blocks\n"))
  end

  def test_a_sleep = assert_refused(/\Aesp_light_sleep_start puts the chip to sleep/, functions: { "esp_light_sleep_start" => [0x4200_0400, []] })

  def test_a_name_that_admits_nothing
    assert_refused(/\Athe list names main, which is no flash code/, list: "#{LIST}flash main\n")
    assert_refused(/\Athe list names gone, which holds no address of an eFuse/, list: "#{LIST}efuse gone\n")
  end

  # A name that says flash, of a function that copies memory, admits the name and no more.
  def test_a_name_of_memory
    copies = { "r_flash_write" => [0x4200_0400, [0x4000_05d0]], "send" => [0x4200_0500, [0x4200_0400]] }
    assert_empty(findings(functions: copies, list: "#{LIST}memory r_flash_write\n"))
    assert_equal 2, findings(functions: copies).size
    programs = copies.merge("r_flash_write" => [0x4200_0400, [0x6000_2000]])
    assert_equal 2, findings(functions: programs, list: "#{LIST}memory r_flash_write\n").size
    assert_refused(/\Athe list names gone, which no function of this firmware is/, list: "#{LIST}memory gone\n")
  end

  def test_a_line_that_the_list_has_not
    assert_raises(Esp32s3Code::Error) { Esp32s3Code.admitted("allow x\n") }
    assert_raises(Esp32s3Code::Error) { Esp32s3Code.admitted("flash\n") }
  end

  def test_the_boot_image
    line = "smlmicro 00000002 0.1-dev ESP32-S3 in QEMU\n".b
    image = ("\0" * 32).b + line + ("\0" * 200).b
    assert_empty Esp32s3Code.image_findings(image, image.bytesize, 32)
    assert_match(/and the slot begins at/, Esp32s3Code.image_findings(image, image.bytesize - 1, 32).join)
    assert_match(/no identity line at 36/, Esp32s3Code.image_findings(image, image.bytesize, 36).join)
    assert_match(/no identity line/, Esp32s3Code.image_findings("".b, 100, 32).join)
  end
end
