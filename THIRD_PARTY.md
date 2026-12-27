# Third-party components

Salaat Journal is distributed under GPL-3.0-or-later (see `LICENSE`). It uses
the following third-party components.

## Prayer-time engine (`SalaatTime.dll`)

A 32-bit Windows DLL built by the separate
[salaattime-engine](https://github.com/ikhlasulov/salaattime-engine) project
(GPL-3.0-or-later wrapper). It contains the Islamic Tools and Libraries (ITL)
prayer-time engine:

- **ITL** — Copyright (c) 2003–2006, 2009–2010 Arabeyes, Thamer Mahmoud.
  LGPL-2.1-or-later. <https://github.com/arabeyes-org/ITL>
- **Umm Al-Qura / Hijri code** — Copyright (c) 2004 Arabeyes, Fayez Alhargan.
- **Hijri library** — Copyright (c) 2004 Arabeyes, Nadim Shaikli.
  LGPL-2.1-or-later.
- Astronomical algorithms are based on VSOP87 and Jean Meeus,
  *Astronomical Algorithms*, 2nd edition, Willmann-Bell, 1998.

The release archive includes the engine's `NOTICE` file with the full
attribution text. The engine DLL is loaded at runtime from the application
folder (or `SALAAT_TIME_DLL`); no engine code is statically linked into
`SalaatJournal.exe`.

## Hijri conversion library

`src/third_party/hijri/` contains the Arabeyes Hijri conversion library by
Nadim Shaikli (LGPL-2.1-or-later), used to convert between Gregorian and
Hijri dates. Formatting and localization helpers in `src/hijri_ru.*` are part
of Salaat Journal (GPL-3.0-or-later).

## City database

`src/assets/SalaatTime.xml` is embedded into the application resources as the
offline city database used by the city picker. It is not downloaded or
modified at runtime.

## Application icon

`src/assets/app-icon.png` and the derived `src/assets/app.ico` use
[Appointment.svg](https://commons.wikimedia.org/wiki/File:Appointment.svg) from
Wikimedia Commons, a Tango-style clock icon derived by Inductiveload from the
original work by the Tango Desktop Project. The file is released into the
public domain.
