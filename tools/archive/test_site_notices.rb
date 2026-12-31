# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "minitest/autorun"
require "tempfile"
require_relative "site_notices"

# The notices of a site that is built, with the options of site_notices.rb: each part that
# the site has is found missing where its notice is left out.
class TestSiteNotices < Minitest::Test
  OPTIONS = ARGV.each_slice(2).to_h { |name, value| [name.delete_prefix("--").to_sym, value] }
  ARGV.clear
  ALL = Parts::ALL + Parts::PAGE

  def site(parts = ALL) = SiteNotices.new(OPTIONS, parts)

  def test_each_part_left_out_is_found
    had = site.had.keys
    assert_equal %w[blake2 compiler-rt js_of_ocaml menhirLib ocaml otoml zstd], had.map(&:id).sort
    had.each { |part| refute_empty site(ALL - [part]).findings, part.name }
  end

  def test_javascript_of_the_other_runtime_is_found
    Tempfile.create("script") do |script|
      script.write(File.read(OPTIONS.fetch(:script)).sub('"use strict";return{}', '"use strict";return{"caml_x":1}'))
      script.close
      assert_match(/has JavaScript of js_of_ocaml/, SiteNotices.new(OPTIONS.merge(script: script.path)).findings.fetch(0))
    end
  end

  def test_the_text_has_the_terms_of_each_part
    assert_empty site.findings
    text = site.text
    ["Stanislav Sedov", "Ulf Adams", "Frederic Cambus", "Copyright INRIA", "Daniil Baturin", "Meta Platforms", "Samuel Neves",
     "with linking exception", "LLVM Exceptions", "may link, statically or dynamically"].each { assert_includes text, _1 }
  end
end
