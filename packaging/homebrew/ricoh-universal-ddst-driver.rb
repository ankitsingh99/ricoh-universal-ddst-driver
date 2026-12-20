class RicohUniversalDdstDriver < Formula
  desc "Native CUPS DDST/GDI/LHPL filters and diagnostics for Ricoh/Lenovo printers"
  homepage "https://github.com/ankitsingh99/ricoh-universal-ddst-driver"
  url "https://github.com/ankitsingh99/ricoh-universal-ddst-driver/archive/refs/tags/v0.3.0.tar.gz"
  license all_of: ["MIT", "GPL-2.0-or-later"]

  depends_on "jbigkit"
  depends_on "libusb" => :optional

  def install
    system "make", "all", "ricohwire", "probe"
    bin.install "ricoh-probe"
    bin.install "ricoh-scan" if File.exist?("ricoh-scan")
    pkgshare.install "rastertoricohddst", "rastertoricohjbig", "rastertoricohlhpl", "rastertoricohgdi"
    (pkgshare/"ppd").install Dir["ppd/*.ppd"]
  end

  def caveats
    <<~EOS
      macOS CUPS sandboxing requires filters in /Library/Printers/Ricoh/Filter owned by root:wheel.
      Run the installer package from GitHub Releases or copy filters & PPDs using sudo make install.
    EOS
  end
end
