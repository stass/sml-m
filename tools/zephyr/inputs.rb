# SPDX-License-Identifier: BSD-2-Clause
# frozen_string_literal: true

require "digest"
require "etc"
require "fileutils"
require "tmpdir"
require_relative "../board/target_text"
require_relative "../board/tool_run"
require_relative "../fetch/fetch"

# The pinned inputs of the Zephyr builds, one set for the boards with an Arm
# core and one for the ESP32-S3: Zephyr with the modules of its manifest that
# the set's firmware needs, each at the manifest's commit; the GNU toolchain
# that compiles Zephyr and the port's glue; the Python packages that Zephyr's
# own build scripts import; and what else the set's builds run. Each lies in
# EXTERNAL in a directory named after its hash, so a changed pin is fetched
# anew.
#
#   ruby inputs.rb SET EXTERNAL
#
# fetches what of the set, arm or esp32s3, is not there yet: the only step here
# that uses the network. On a host that a vendor has no build for it fetches
# nothing.
#
#   ruby inputs.rb --absent SET EXTERNAL
#
# fetches nothing and prints one line, why EXTERNAL does not serve the set's
# builds here, or nothing when it does.
module ZephyrInputs
  class Error < StandardError; end

  # An archive: its name, the place it is fetched from and its hash.
  Archive = Data.define(:name, :url, :sha256) do
    def dir(external) = File.join(external, "#{name}-#{sha256}")
    def fetch(external) = Fetch.fetch(url, sha256:, into: dir(external))
  end

  # A library that its maker gives without its source: one file, which stays as it is.
  Library = Data.define(:name, :url, :sha256) do
    def dir(external) = File.join(external, "#{name}-#{sha256}")
    def fetch(external) = Fetch.fetch(url, sha256:, into: dir(external), packed: true)
    def file(external) = File.join(dir(external), File.basename(url))
  end

  # One release of a vendor's tool, which has a build for each of some hosts:
  # what a diagnostic calls it, its address with BUILD for the build's name, and
  # by host the build's name and hash.
  HostTool = Data.define(:name, :title, :url, :builds) do
    def on(host)
      build, sha256 = builds.fetch(host) { raise Error, "#{title} has no build for #{host.join(' ')}" }
      Archive.new(name:, url: url.sub("BUILD", build), sha256:)
    end

    def here = on(Etc.uname.values_at(:sysname, :machine))
    def dir(external) = here.dir(external)
    def fetch(external) = here.fetch(external)
  end

  def self.github(name, repository, commit, sha256)
    Archive.new(name:, url: "https://codeload.github.com/zephyrproject-rtos/#{repository}/tar.gz/#{commit}", sha256:)
  end
  private_class_method :github

  # Python packages, by the hashes of the list NAME.txt beside this file. Some
  # are compiled for one release of CPython, which the directory's name tells.
  class Packages
    RELEASES = %w[3.13 3.14].freeze
    SECONDS = 300

    attr_reader :name

    def initialize(name)
      @name = name
      @list = File.join(__dir__, "#{name}.txt")
    end

    # The interpreter: the first of RELEASES on PATH.
    def python
      @python ||= RELEASES.reverse.map { "python#{_1}" }.find { ToolRun.run([_1, "--version"], 20).ok? } ||
                  raise(Error, "Zephyr's build scripts need CPython #{RELEASES.join(' or ')} on PATH")
    end

    def dir(external)
      File.join(external, "#{name}-#{python}-#{Digest::SHA256.file(@list).hexdigest}")
    end

    def fetch(external)
      into = dir(external)
      return into if File.directory?(into)

      FileUtils.mkdir_p(external)
      Dir.mktmpdir(".fetch-", external) do |work|
        staged = File.join(work, "packages")
        pip = ToolRun.run([python, "-I", "-m", "pip", "--isolated", "--disable-pip-version-check", "install",
                           "--no-cache-dir", "--no-deps", "--no-compile", "--only-binary", ":all:",
                           "--require-hashes", "--index-url", "https://pypi.org/simple",
                           "--target", staged, "--requirement", @list], SECONDS)
        raise Error, "pip #{pip.ending}: #{ToolRun.lines(pip.output).last(3).map { TargetText.new(_1).escaped }.join('; ')}" unless pip.ok?

        Fetch.rename(staged, into)
      end
      into
    end
  end

  # What Zephyr's build scripts import, and what the ESP32-S3's builds add.
  PACKAGES = Packages.new("python-packages")
  ESP32S3_PACKAGES = Packages.new("python-packages-esp32s3")

  # What one kind of board is built from. fetched_by: the make target that
  # fetches the set. variant: Zephyr's name for the way its toolchain is given,
  # by variant_variable, which holds variant_path within the toolchain. libraries: what a module links
  # and has no source of. tools: what the builds run besides, by name.
  InputSet = Data.define(:fetched_by, :version, :zephyr, :modules, :variant, :variant_variable, :variant_path,
                         :toolchain, :packages, :libraries, :tools) do
    def all = [zephyr, *modules, *libraries, toolchain, *packages, *tools.values]

    # Whether a vendor has no build for this host comes before any download.
    def fetch(external)
      all.each { _1.dir(external) }
      all.each { puts "fetch: #{_1.name} -> #{_1.fetch(external)}" }
    end

    # Why EXTERNAL does not serve this set's builds here, or nil. What no fetch
    # mends, a host that a vendor has no build for, is told alone.
    def absent(external)
      names = all.reject { File.directory?(_1.dir(external)) }.map(&:name)
      return if names.empty?

      "#{external} does not hold #{names.join(', ')}: run make #{fetched_by} first, the one step that uses the network"
    rescue Error => e
      e.message
    end
  end

  # What Zephyr's Bluetooth host takes its ciphers from, at the commits of both releases' manifests.
  CRYPTO = [
    github("mbedtls", "mbedtls", "c43f34b93797e81fd0257c30004dcd0ae332ae51",
           "68545f60ac5f18e4d32cf8f17057f2ae7969536ea70d5b6388cc70e1c6905975"),
    github("tf-psa-crypto", "tf-psa-crypto", "765af96a20a2b408474dcd950372ba9af4d26b62",
           "5ffd30eb38f556730dd4d8bf9759d739daa7a7d398ab69875165bf573339b5c6"),
    github("tf-psa-crypto-drivers", "tf-psa-crypto-drivers", "edb74a92e602cd21a218836aff41a0600229978c",
           "cbfed0a83a8500f7b8957b8e357a63e8339dbf7c1304f9c224176cac9b006011")
  ].freeze

  # Arm's GNU toolchain is one release with a build for each development host.
  ARM = InputSet.new(
    fetched_by: "fetch-zephyr",
    version: "4.5.0",
    zephyr: github("zephyr", "zephyr", "41d10b59730406bbab4ca9f1fbbe9e96aafb4966",
                   "fd25cc185d8d8fccd9d4cc2ae283b4a5e66263e2923d200eec004f9af2c2c68c"),
    modules: [
      github("cmsis_6", "CMSIS_6", "1c1840af7a7e757d6e2fec3ddb0e5ce0dfcc93c8",
             "4ee154a85f45bdd27b35c7341ce4ac487a863a2c9c513d3baa19302f77934649"),
      github("hal_nordic", "hal_nordic", "c708b9fe1b7a36090c468374811a6e934b97e54a",
             "f764e758797fd541240516adcdcb77a5f86b2886b3d70b6af9b61f60c1ccfcd8"),
      *CRYPTO,
      github("segger", "segger", "50892fdbcf2f570e67baa72b8894a66b16946f72",
             "c33603042787c3564695f0a922309e7d49f3afdc1501c838c46c9318a0dba5d7")
    ],
    variant: "gnuarmemb",
    variant_variable: "GNUARMEMB_TOOLCHAIN_PATH",
    variant_path: "",
    toolchain: HostTool.new(
      name: "arm-gnu-toolchain",
      title: "Arm's GNU toolchain 14.2.rel1",
      url: "https://developer.arm.com/-/media/Files/downloads/gnu/14.2.rel1/binrel/" \
           "arm-gnu-toolchain-14.2.rel1-BUILD-arm-none-eabi.tar.xz",
      builds: {
        %w[Darwin x86_64] => ["darwin-x86_64", "2d9e717dd4f7751d18936ae1365d25916534105ebcb7583039eff1092b824505"],
        %w[Darwin arm64] => ["darwin-arm64", "c7c78ffab9bebfce91d99d3c24da6bf4b81c01e16cf551eb2ff9f25b9e0a3818"],
        %w[Linux x86_64] => ["x86_64", "62a63b981fe391a9cbad7ef51b17e49aeaa3e7b0d029b36ca1e9c3b2a9b78823"],
        %w[Linux aarch64] => ["aarch64", "87330bab085dd8749d4ed0ad633674b9dc48b237b61069e3b481abd364d0a684"]
      }
    ),
    packages: [PACKAGES],
    libraries: [],
    tools: {}
  )

  # What Espressif calls its builds, the same for every tool.
  ESPRESSIF_BUILDS = {
    %w[Darwin x86_64] => "x86_64-apple-darwin", %w[Darwin arm64] => "aarch64-apple-darwin",
    %w[Linux x86_64] => "x86_64-linux-gnu", %w[Linux aarch64] => "aarch64-linux-gnu"
  }.freeze

  # A release of Espressif's on GitHub, with the hash of each build by its name.
  def self.espressif(name, title, path, hashes)
    HostTool.new(name:, title:, url: "https://github.com/espressif/#{path}-BUILD.tar.xz",
                 builds: ESPRESSIF_BUILDS.transform_values { [_1, hashes.fetch(_1)] })
  end
  private_class_method :espressif

  # Espressif's, at the commits that hal_espressif's zephyr/module.yml names.
  def self.espressif_library(name, repository, commit, sha256)
    Library.new(name:, url: "https://github.com/espressif/#{repository}/raw/#{commit}/esp32s3/lib#{name}.a",
                sha256:)
  end
  private_class_method :espressif_library

  # The clang compiles the runtime, and nothing of Zephyr. esptool is the
  # program that makes a boot image of a linked firmware; its archive is its
  # Python source, and the second list holds what that imports for this and,
  # for a Mac, the library SDL2, which the emulator is linked to.
  ESP32S3 = InputSet.new(
    fetched_by: "fetch-esp32s3",
    version: "4.5.1",
    zephyr: github("zephyr", "zephyr", "refs/tags/v4.5.1",
                   "d09a498671cb9d9bc0aadc3d2a81374a593ed24506ac656ffa1085eee3618f27"),
    modules: [
      github("hal_espressif", "hal_espressif", "cc81db00233af6020f2fea9fbb0d0098fb3d0d86",
             "21eb65ab1b9f4ce09e286550f16080cb8f1dc697eabc3cc098cbcabb6d19b182"),
      *CRYPTO
    ],
    variant: "cross-compile",
    variant_variable: "CROSS_COMPILE",
    variant_path: "/bin/xtensa-esp32s3-elf-",
    toolchain: espressif("xtensa-esp-elf", "Espressif's GCC 15.2.0",
                         "crosstool-NG/releases/download/esp-15.2.0_20251204/xtensa-esp-elf-15.2.0_20251204",
                         {
                           "x86_64-apple-darwin" => "96da1fcf01e2ac89819d1e336ca9e27762c35ea120627b89de8fd482f42c54f8",
                           "aarch64-apple-darwin" => "68d3fb1e75c6bb1b88c6a2c74977abd51efd09b560a99149bafdcf403cb21941",
                           "x86_64-linux-gnu" => "3d50f5cd5f173acfd524e07c1cd69bc99585731a415ca2e5bce879997fe602b8",
                           "aarch64-linux-gnu" => "c8a8255009803036ba3def98a97a7134ee5a8ac5db048425e126fcf07f27ce1c"
                         }),
    packages: [PACKAGES, ESP32S3_PACKAGES],
    # The radio: the controller of Bluetooth, its baseband, and what sets the radio's analog half.
    libraries: [
      espressif_library("btdm_app", "esp32c3-bt-lib", "0a08c4b32f3666003080b662a1a61794da24ff0f",
                        "513488f088f7806c5a815580fd00e189265962a8824091b1e60618b7f345d0c1"),
      espressif_library("btbb", "esp-phy-lib", "e37ecdc9c1e93fefda5b1a99f09bd979046d0720",
                        "4d60de87cad0fa9519d68e0e40778a68dc61af040853fd0b5c45efa2a010ee94"),
      espressif_library("phy", "esp-phy-lib", "e37ecdc9c1e93fefda5b1a99f09bd979046d0720",
                        "038ac2bc37dc297e295811bc095d2b360a49aa0dddaa51ccb4b60ce2d1b2b73f")
    ],
    tools: {
      clang: espressif("esp-clang", "Espressif's clang 22.1.4",
                       "llvm-project/releases/download/esp-22.1.4_20260825/clang-esp-22.1.4_20260825",
                       {
                         "x86_64-apple-darwin" => "1fc6fc8a2e4024dab9c08d9ad6a86bc1595e517d8a51574cccf5208749698cf1",
                         "aarch64-apple-darwin" => "2644010ec3da4a2db653dda99260c2a39d93625452e3bfb9e9b26c035b23e43c",
                         "x86_64-linux-gnu" => "4700ed4eb331d70d2e8b0846a233b299f43f958d2ab824ce886764d8bd6eb0a1",
                         "aarch64-linux-gnu" => "f194646d7bda2ddcdb2e016421a34177bf0eb115b5379256f4f3aa01f623cdf7"
                       }),
      emulator: espressif("esp-qemu", "Espressif's QEMU 9.2.2-20261109",
                          "qemu/releases/download/esp-develop-9.2.2-20261109/" \
                          "qemu-xtensa-softmmu-esp_develop_9.2.2_20261109",
                          {
                            "x86_64-apple-darwin" => "f0d0e055fb4e190cc2c652f0591f74ea00e543acd7b88cde7e34d24f51f87d11",
                            "aarch64-apple-darwin" => "35d0b68908c90697f997543e0c604d4462b46abff7c4bcb07ba513dcc300c792",
                            "x86_64-linux-gnu" => "fbc3bffa9fa71192847969a627a584aabe2e86d85bed4902a096ff06c2b8a815",
                            "aarch64-linux-gnu" => "dad4a8f44b5649b1f110963d479a77edb0ad2484cde79403e3a19c50efdd5281"
                          }),
      esptool: Archive.new(name: "esptool",
                           url: "https://files.pythonhosted.org/packages/5d/73/" \
                                "0b88aaf4e40cd8a18294ac79fe7cbc8730c027f2567dd324d954a814df38/esptool-5.7.0.tar.gz",
                           sha256: "cc5e66bfa7e0e01ac814c12618abf56e2d793d92827820f65755c6c128034da5")
    }
  )

  SETS = { "arm" => ARM, "esp32s3" => ESP32S3 }.freeze

  def self.main(argv)
    asked = argv.first == "--absent"
    name, external, *rest = argv.drop(asked ? 1 : 0)
    abort "usage: ruby inputs.rb [--absent] #{SETS.keys.join('|')} EXTERNAL" unless SETS.key?(name) && external && rest.empty?

    return SETS[name].fetch(external) unless asked

    reason = SETS[name].absent(external)
    puts reason if reason
  rescue Error, Fetch::Error, ToolRun::Unreaped, SystemCallError => e
    abort "fetch: #{e.message}"
  end
end

ZephyrInputs.main(ARGV) if $PROGRAM_NAME == __FILE__
