# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require_relative "notices"
require_relative "../zephyr/inputs"

# The directories that the paths in the table of parts begin with (parts.rb): those of
# the sources that a part is told by, and those of the files with its terms.
class Places
  ROOT = File.expand_path("../..", __dir__)

  # build is the build directory, with the pinned sources in its external/; packages are
  # those of the compiler (packages.rb), and toolchain is the Arm toolchain, if there is
  # one.
  def initialize(build, packages, toolchain: nil)
    @build = build
    @packages = packages
    @toolchain = toolchain
  end

  # The directories of sources, each with the name that stands for it in a pattern.
  def sources
    pinned = Dir.glob(File.join(@build, "external/*-*")).to_h { |path| [path, File.basename(path)[/\A(.+?)-\h{64}\z/, 1]] }
    { ROOT => "ours", @build => "built", @toolchain => "toolchain" }.merge(pinned.compact).select { |directory, _| directory }
  end

  # The files with a part's terms, as one text.
  def terms(part)
    Notices.terms(part.terms.map { |path| [path.sub(%r{\A(?:here/notices|package)/}, ""), File.binread(file(path))] })
  end

  # The one pinned source called name, whose directory ends in its digest. Zephyr
  # is there in two releases, whose texts of licenses are the same: that of the ESP32-S3's
  # builds and that of the others, which is taken.
  def external(name)
    pinned = ZephyrInputs::ARM.all.find { _1.name == name }&.dir(File.join(@build, "external"))
    return pinned if pinned && File.directory?(pinned)

    found = Dir.glob(File.join(@build, "external/#{name}-*")).grep(/#{Regexp.escape(name)}-\h{64}\z/)
    return found.first if found.size == 1

    raise Refused, "#{@build}/external has #{found.size} directories of #{name}: one is needed"
  end

  private

  def file(path)
    place, rest = path.split("/", 2)
    case place
    when "here" then File.join(__dir__, rest)
    when "toolchain" then File.join(@toolchain, rest)
    when "package" then File.join(@packages.documents(File.dirname(rest)), File.basename(rest))
    else File.join(external(place), rest)
    end
  end
end
