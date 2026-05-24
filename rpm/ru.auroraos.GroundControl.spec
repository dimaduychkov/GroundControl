%define __requires_exclude ^(libMfwMap.*).*$
%define __provides_exclude_from ^%{_datadir}/%{name}/lib/.*$

Name:       ru.auroraos.GroundControl
Summary:    Приложение для управления БПЛА
Version:    0.1
Release:    1
License:    BSD-3-Clause
URL:        https://auroraos.ru
Source0:    %{name}-%{version}.tar.bz2

Provides:       application(ru.auroraos.GroundControl.desktop)

Requires:   libauroraapp
Requires:   streamcamera
Requires:   streamcamera-qt5
Requires:   qt5-qtpositioning

BuildRequires:  pkgconfig(auroraapp)
BuildRequires:  pkgconfig(streamcamera)
BuildRequires:  pkgconfig(streamcamera-qt5)
BuildRequires:  pkgconfig(Qt5Core)
BuildRequires:  pkgconfig(Qt5Gui)
BuildRequires:  pkgconfig(Qt5Qml)
BuildRequires:  pkgconfig(Qt5Quick)
BuildRequires:  pkgconfig(Qt5Positioning)


%description
Приложение для управления БПЛА на Аврора ОС.

%prep
%autosetup

%build
%qmake5
%make_build

%install
%make_install

%files
%defattr(-,root,root,-)
%{_bindir}/%{name}
%{_datadir}/applications/%{name}.desktop
%{_datadir}/icons/hicolor/*/apps/%{name}.png
%dir %{_datadir}/%{name}
%{_datadir}/%{name}/qml
%{_datadir}/%{name}/lib/
%{_datadir}/%{name}/translations/
