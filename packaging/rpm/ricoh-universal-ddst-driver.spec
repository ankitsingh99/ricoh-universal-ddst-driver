Name:           ricoh-universal-ddst-driver
Version:        0.3.0
Release:        1%{?dist}
Summary:        Native CUPS DDST/GDI/LHPL filters and RtScan CLI for Ricoh and Lenovo printers

License:        MIT and GPL-2.0-or-later
URL:            https://github.com/ankitsingh99/ricoh-universal-ddst-driver
Source0:        %{url}/archive/refs/tags/v%{version}.tar.gz

BuildRequires:  gcc make cups-devel jbigkit-devel libusb1-devel pkgconfig
Requires:       cups jbigkit-libs ghostscript libusb1

%description
Native CUPS raster filters (rastertoricohddst, rastertoricohjbig,
rastertoricohlhpl, rastertoricohgdi), PPD profiles, ricoh-probe diagnostics,
and optional RtScan USB scanner tool (ricoh-scan).

%prep
%autosetup

%build
make %{?_smp_mflags} all ricohwire probe

%install
make DESTDIR=%{buildroot} install
install -Dm755 ricoh-probe %{buildroot}%{_bindir}/ricoh-probe

%files
%license LICENSE
%doc README.md SUPPORTED_MODELS.md
%{_bindir}/ricoh-probe
%{_prefix}/lib/cups/filter/rastertoricoh*
%{_datadir}/ppd/cupsfilters/ricoh-sp*.ppd
%optional %{_prefix}/local/bin/ricoh-scan
