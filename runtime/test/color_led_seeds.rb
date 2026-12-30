# frozen_string_literal: true

# color_led_seeds.rb SOURCE OUT NAME
#
# Writes the driver of color LEDs with the fault NAME to OUT, for the test that
# must fail over it.

require_relative "seeded_source"

SEEDS = {
  # A store of a pixel while the frame is on the wire.
  "set_through" => { "return (refuse(g, SMLM_KINDS_ERROR_ColorLed_strip_set_Busy));" => "(void)0;" },
  # A second frame while one is.
  "show_through" => { "return (refuse(g, SMLM_KINDS_ERROR_ColorLed_strip_show_Busy));" => "(void)0;" },
  # Two bytes of an order exchanged.
  "exchanged" => { "order_rgb] = { 24, 16, 8 }" => "order_rgb] = { 16, 24, 8 }" },
  # A line without an order that means a strip's, whatever the entry says.
  "usual_ignored" => { "g->order = strip->usual_order;" => "g->order = SMLM_KINDS_WORD_ColorLed_strip_order_grb;" },
  # An index held to the kind's greatest length.
  "greatest_length" => { "index >= g->pixels" => "index >= 65535" },
  # An end under hold that leaves its frame to the next holder.
  "frame_kept" => {
    "} else {\n\t\tg->functions->off(g, place);" => "} else {"
  },
  # An end that sends no dark frame, whatever the policy.
  "end_skipped" => { "if (darken(g, place, true))" => "if (false)" },
  # The pad of a generator that stopped released, which is that generator's to leave.
  "stopped_released" => { "if (darken(g, place, true))\n\t\t\treturn;" => "if (darken(g, place, true))\n\t\t\treturn;\n\t\tsmlm_pin_release(g->pin);" },
  # A reset that looks for a frame before it leaves its mark.
  "looks_first" => {
    "(void)end;\n\tatomic_store(&g->ending, 1);" =>
      "const void *const out = atomic_load(&g->out);\n\n\t(void)end;\n\tatomic_store(&g->ending, 1);",
    "if (atomic_load(&g->out) == NULL &&" => "if (out == NULL &&"
  },
  # A signal only after a refused show.
  "set_untold" => {
    "return (refuse(g, SMLM_KINDS_ERROR_ColorLed_strip_set_Busy));" =>
      "return (SMLM_KINDS_ERROR_ColorLed_strip_set_Busy);"
  },
  # A signal after every frame.
  "always_told" => { "if (atomic_load(&g->refused) != 0)" => "if (true)" },
  # A doorbell that rings only where the program was refused.
  "quiet_unrung" => {
    "smlm_device_ready(&g->ready);\n\t}\n\tsmlm_color_led_ring();" =>
      "smlm_device_ready(&g->ready);\n\t\tsmlm_color_led_ring();\n\t}"
  },
  # A refusal that does not look whether the frame ended before its note.
  "looks_once" => {
    "atomic_store(&g->refused, 1);\n\tif (atomic_load(&g->out) == NULL)" =>
      "atomic_store(&g->refused, 1);\n\tif (false)"
  },
  # An end with no frame out that lets the pad go.
  "none_out" => { "if (place == NULL)\n\t\treturn;" => "" }
}.freeze

SeededSource.write(SEEDS, ARGV)
