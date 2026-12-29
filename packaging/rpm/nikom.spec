%global debug_package %{nil}
%if %{undefined is_dev}
%global is_dev 1
%endif

Name:           nikom
Version:        2.6.1
%if 0%{?is_dev} && "%{?git_hash}" != ""
Release:        0.1.dev.git%{git_hash}%{?dist}
%else
Release:        0.1.dev%{?dist}
%endif
Summary:        NiKom BBS native daemon and utilities

License:        MIT
URL:            https://github.com/punktniklas/NiKom
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  flexcat
BuildRequires:  gcc
BuildRequires:  make
BuildRequires:  regina-rexx-devel
BuildRequires:  systemd-rpm-macros
Recommends:     lrzsz
Suggests:       lha, unzip

%{?systemd_ordering}
OrderWithRequires(pre): systemd

%description
NiKom is a classic Amiga KOM/BBS system. This package provides the native
multi-threaded POSIX daemon (nikomd), database initializer (InitNiKom),
administrative CLI tools (SetNodeState, CryptPasswords, NiKomFido,
nikom-rx, nikom-run), localization catalogs, door examples, and
distribution skeleton files. It is binary
compatible with Amiga m68k 32-bit big-endian NiKom .dat files.

%prep
%autosetup -n %{name}-%{version}

%build
mkdir -p Catalogs/svenska
# FlexCat exits 5 (Amiga RETURN_WARN) on the intentional 0xab stylesheet tags.
flexcat Catalogs/NiKom.cd Catalogs/NiKom_svenska.ct CATALOG Catalogs/svenska/NiKom.catalog QUIET || [ $? -eq 5 ]
flexcat Catalogs/NiKom.cd Include/CatalogDefaults.h=/usr/lib/flexcat/CatComp_h.sd QUIET || [ $? -eq 5 ]
test -s Catalogs/svenska/NiKom.catalog
test -s Include/CatalogDefaults.h
%if 0%{?is_dev} && "%{?git_hash}" != ""
%make_build -f linux.mk EXTRA_CFLAGS="-fPIE" GIT_HASH=%{git_hash}
%else
%make_build -f linux.mk EXTRA_CFLAGS="-fPIE"
%endif

%install
install -d -m 0755 %{buildroot}%{_bindir}
install -m 0755 nikomd %{buildroot}%{_bindir}/nikomd
install -m 0755 InitNiKom/build-linux/InitNiKom %{buildroot}%{_bindir}/InitNiKom
install -m 0755 Tools/SetNodeState/build-linux/SetNodeState %{buildroot}%{_bindir}/SetNodeState
install -m 0755 Tools/CryptPasswords/build-linux/CryptPasswords %{buildroot}%{_bindir}/CryptPasswords
install -m 0755 Tools/NiKomFido/build-linux/NiKomFido %{buildroot}%{_bindir}/NiKomFido
install -m 0755 Tools/NiKomRx/build-linux/nikom-rx %{buildroot}%{_bindir}/nikom-rx
install -m 0755 scripts/systemd/nikom-run %{buildroot}%{_bindir}/nikom-run

# Read-only catalogs, distribution skeleton, and helper scripts (root:root)
install -d -m 0755 %{buildroot}%{_datadir}/nikom/Catalogs/svenska
install -m 0644 Catalogs/svenska/NiKom.catalog \
  %{buildroot}%{_datadir}/nikom/Catalogs/svenska/NiKom.catalog
cp -a DistrSkeleton %{buildroot}%{_datadir}/nikom/
find %{buildroot}%{_datadir}/nikom/DistrSkeleton -type d -exec chmod 0755 {} +
find %{buildroot}%{_datadir}/nikom/DistrSkeleton -type f -exec chmod 0644 {} +

cp -a Extras %{buildroot}%{_datadir}/nikom/
find %{buildroot}%{_datadir}/nikom/Extras -type d -exec chmod 0755 {} +
find %{buildroot}%{_datadir}/nikom/Extras -type f -exec chmod 0644 {} +

install -d -m 0755 %{buildroot}%{_datadir}/nikom/scripts
install -m 0755 scripts/normalize-case.sh %{buildroot}%{_datadir}/nikom/scripts/
install -m 0644 scripts/normalize-case.dos %{buildroot}%{_datadir}/nikom/scripts/

# systemd unit and sysusers definition
install -d -m 0755 %{buildroot}%{_unitdir}
sed 's|/usr/local/bin/nikomd|%{_bindir}/nikomd|g' scripts/systemd/nikomd@.service \
  > %{buildroot}%{_unitdir}/nikomd@.service
chmod 0644 %{buildroot}%{_unitdir}/nikomd@.service

install -d -m 0755 %{buildroot}%{_sysusersdir}
install -m 0644 scripts/systemd/nikom.sysusers.conf %{buildroot}%{_sysusersdir}/%{name}.conf

# Config and state base directories
install -d -m 0750 %{buildroot}%{_sysconfdir}/nikomd
install -d -m 0755 %{buildroot}%{_sharedstatedir}/nikom

%pre
if command -v systemd-sysusers >/dev/null 2>&1; then
  systemd-sysusers --replace=%{_sysusersdir}/%{name}.conf - <<'EOF' || :
u nikom - "NiKom BBS daemon" /var/lib/nikom /sbin/nologin
EOF
fi

%post
%systemd_post nikomd@.service

%preun
%systemd_preun nikomd@.service

%postun
%systemd_postun nikomd@.service

%files
%license LICENSE.txt
%doc LINUX.md ReleaseNotes.txt
%{_bindir}/nikomd
%{_bindir}/InitNiKom
%{_bindir}/SetNodeState
%{_bindir}/CryptPasswords
%{_bindir}/NiKomFido
%{_bindir}/nikom-rx
%{_bindir}/nikom-run
%{_datadir}/nikom/
%{_unitdir}/nikomd@.service
%{_sysusersdir}/%{name}.conf
%dir %attr(0750,root,nikom) %{_sysconfdir}/nikomd
%dir %attr(0755,root,root) %{_sharedstatedir}/nikom

%changelog
* Fri Dec 18 2026 NiKom Packager <nikom@localhost> - 2.6.1-0.1.dev
- Initial native POSIX RPM package for NiKom BBS
