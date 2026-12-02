Name:           explorer-fm
Version:        0.1.0
Release:        1%{?dist}
Summary:        Windows 11-style file explorer for Linux
License:        MIT
BuildRequires:  cmake, gcc-c++, qt6-qtbase-devel, qt6-qtsvg-devel, qt6-qtpdf-devel
Requires:       qt6-qtbase, qt6-qtsvg
Source0:        %{name}-%{version}-src.tar.gz
%description
Qt 6 file explorer with tabs, undo/redo, conflict handling and previews. Offline only.
%prep
%autosetup -n %{name}-%{version}
%build
%cmake
%cmake_build
%install
%cmake_install
%files
%{_bindir}/explorer-fm
%{_datadir}/applications/explorer-fm.desktop
%{_datadir}/icons/hicolor/scalable/apps/explorer-fm.svg
